"""
LLM 代理服务
提供边缘 LLM 推理能力，降低端侧延迟和成本
"""

import httpx
import time
import json
from typing import Optional, Dict, Any, List
from pydantic import BaseModel
from datetime import datetime
from collections import defaultdict
import asyncio

# ===== 数据模型 =====

class Message(BaseModel):
    role: str  # system, user, assistant
    content: str

class LLMChatRequest(BaseModel):
    robot_id: str
    model: Optional[str] = "qwen-turbo"
    messages: List[Message]
    temperature: Optional[float] = 0.7
    max_tokens: Optional[int] = 500
    stream: Optional[bool] = False

class VisionContent(BaseModel):
    type: str  # text or image_url
    text: Optional[str] = None
    image_url: Optional[Dict[str, str]] = None

class VisionMessage(BaseModel):
    role: str
    content: List[VisionContent]

class LLMVisionRequest(BaseModel):
    robot_id: str
    model: Optional[str] = "qwen-vl-max"
    messages: List[VisionMessage]
    temperature: Optional[float] = 0.7
    max_tokens: Optional[int] = 500

class LLMResponse(BaseModel):
    success: bool
    content: str
    error_message: Optional[str] = None
    inference_time_ms: float
    token_count: Optional[int] = None
    model: str
    cached: bool = False

# ===== LLM 代理服务 =====

class LLMProxyService:
    """LLM 代理服务"""
    
    def __init__(self, api_key: str, base_url: str):
        self.api_key = api_key
        self.base_url = base_url
        self.client = httpx.AsyncClient(timeout=30.0)
        
        # 缓存配置
        self.enable_cache = True
        self.cache_ttl_seconds = 300  # 5分钟
        self.prompt_cache: Dict[str, tuple] = {}  # key -> (response, timestamp)
        
        # 统计信息
        self.stats = defaultdict(int)
        self.total_tokens = 0
        self.total_requests = 0
        self.cache_hits = 0
    
    async def chat(self, request: LLMChatRequest) -> LLMResponse:
        """文本对话"""
        start_time = time.time()
        
        # 检查缓存
        cache_key = self._get_cache_key(request.messages, request.model)
        cached_response = self._get_from_cache(cache_key)
        
        if cached_response:
            self.cache_hits += 1
            cached_response.cached = True
            cached_response.inference_time_ms = (time.time() - start_time) * 1000
            return cached_response
        
        try:
            # 构建请求
            payload = {
                "model": request.model,
                "messages": [msg.dict() for msg in request.messages],
                "temperature": request.temperature,
                "max_tokens": request.max_tokens,
            }
            
            if request.stream:
                payload["stream"] = True
            
            # 调用上游 LLM API
            headers = {
                "Authorization": f"Bearer {self.api_key}",
                "Content-Type": "application/json"
            }
            
            response = await self.client.post(
                f"{self.base_url}/chat/completions",
                headers=headers,
                json=payload
            )
            
            response.raise_for_status()
            result = response.json()
            
            # 解析响应
            content = result["choices"][0]["message"]["content"]
            token_count = result.get("usage", {}).get("total_tokens", 0)
            
            inference_time = (time.time() - start_time) * 1000
            
            llm_response = LLMResponse(
                success=True,
                content=content,
                inference_time_ms=inference_time,
                token_count=token_count,
                model=request.model
            )
            
            # 更新统计
            self.total_requests += 1
            self.total_tokens += token_count
            self.stats[request.robot_id] += 1
            
            # 缓存响应
            if self.enable_cache:
                self._save_to_cache(cache_key, llm_response)
            
            return llm_response
            
        except Exception as e:
            return LLMResponse(
                success=False,
                content="",
                error_message=str(e),
                inference_time_ms=(time.time() - start_time) * 1000,
                model=request.model
            )
    
    async def vision_chat(self, request: LLMVisionRequest) -> LLMResponse:
        """视觉对话"""
        start_time = time.time()
        
        try:
            # 构建请求
            payload = {
                "model": request.model,
                "messages": [
                    {
                        "role": msg.role,
                        "content": [c.dict(exclude_none=True) for c in msg.content]
                    }
                    for msg in request.messages
                ],
                "temperature": request.temperature,
                "max_tokens": request.max_tokens,
            }
            
            headers = {
                "Authorization": f"Bearer {self.api_key}",
                "Content-Type": "application/json"
            }
            
            response = await self.client.post(
                f"{self.base_url}/chat/completions",
                headers=headers,
                json=payload
            )
            
            response.raise_for_status()
            result = response.json()
            
            content = result["choices"][0]["message"]["content"]
            token_count = result.get("usage", {}).get("total_tokens", 0)
            
            inference_time = (time.time() - start_time) * 1000
            
            # 更新统计
            self.total_requests += 1
            self.total_tokens += token_count
            self.stats[request.robot_id] += 1
            
            return LLMResponse(
                success=True,
                content=content,
                inference_time_ms=inference_time,
                token_count=token_count,
                model=request.model
            )
            
        except Exception as e:
            return LLMResponse(
                success=False,
                content="",
                error_message=str(e),
                inference_time_ms=(time.time() - start_time) * 1000,
                model=request.model
            )
    
    def _get_cache_key(self, messages: List[Message], model: str) -> str:
        """生成缓存键"""
        msg_str = json.dumps([msg.dict() for msg in messages], sort_keys=True)
        return f"{model}:{hash(msg_str)}"
    
    def _get_from_cache(self, key: str) -> Optional[LLMResponse]:
        """从缓存获取"""
        if not self.enable_cache:
            return None
        
        if key not in self.prompt_cache:
            return None
        
        response, timestamp = self.prompt_cache[key]
        
        # 检查是否过期
        if time.time() - timestamp > self.cache_ttl_seconds:
            del self.prompt_cache[key]
            return None
        
        return response
    
    def _save_to_cache(self, key: str, response: LLMResponse):
        """保存到缓存"""
        if not self.enable_cache:
            return
        
        self.prompt_cache[key] = (response, time.time())
        
        # 限制缓存大小
        if len(self.prompt_cache) > 1000:
            # 删除最旧的条目
            oldest_key = min(self.prompt_cache.keys(), 
                           key=lambda k: self.prompt_cache[k][1])
            del self.prompt_cache[oldest_key]
    
    def get_statistics(self) -> Dict[str, Any]:
        """获取统计信息"""
        cache_hit_rate = (self.cache_hits / max(self.total_requests, 1)) * 100
        
        return {
            "total_requests": self.total_requests,
            "total_tokens": self.total_tokens,
            "cache_hits": self.cache_hits,
            "cache_hit_rate": f"{cache_hit_rate:.2f}%",
            "avg_tokens_per_request": self.total_tokens / max(self.total_requests, 1),
            "requests_by_robot": dict(self.stats),
            "cache_size": len(self.prompt_cache)
        }
    
    def clear_cache(self):
        """清空缓存"""
        self.prompt_cache.clear()
        self.cache_hits = 0
    
    async def close(self):
        """关闭客户端"""
        await self.client.aclose()
