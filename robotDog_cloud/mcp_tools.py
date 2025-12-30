"""
MCP Tools 云端托管服务
支持动态工具注册和执行，扩展机器人能力
"""

from pydantic import BaseModel
from typing import Optional, List, Dict, Any, Callable
from datetime import datetime
import json
import asyncio

# ===== 数据模型 =====

class ToolParameter(BaseModel):
    """工具参数定义"""
    name: str
    type: str  # string, number, boolean, object
    description: str
    required: bool = True
    default: Optional[Any] = None

class ToolDefinition(BaseModel):
    """工具定义"""
    tool_id: str
    name: str
    description: str
    category: str  # motion, perception, utility, cloud
    parameters: List[ToolParameter]
    returns: str  # 返回值描述
    cloud_only: bool = False  # 是否仅云端可执行
    version: str = "1.0.0"
    created_at: datetime
    updated_at: datetime

class ToolExecutionRequest(BaseModel):
    """工具执行请求"""
    tool_id: str
    robot_id: str
    params: Dict[str, Any]
    timeout_ms: Optional[int] = 30000

class ToolExecutionResult(BaseModel):
    """工具执行结果"""
    tool_id: str
    robot_id: str
    success: bool
    result: Optional[Any] = None
    error_message: Optional[str] = None
    execution_time_ms: float
    timestamp: datetime

# ===== MCP 工具注册表 =====

class MCPToolRegistry:
    """MCP 工具注册表"""
    
    def __init__(self):
        # 工具存储
        self.tools: Dict[str, ToolDefinition] = {}  # tool_id -> ToolDefinition
        self.tool_handlers: Dict[str, Callable] = {}  # tool_id -> handler function
        
        # 分类索引
        self.tools_by_category: Dict[str, List[str]] = {}  # category -> [tool_ids]
        
        # 统计
        self.total_executions = 0
        self.successful_executions = 0
        self.failed_executions = 0
        
        # 注册内置工具
        self._register_builtin_tools()
    
    def register_tool(
        self,
        tool: ToolDefinition,
        handler: Optional[Callable] = None
    ) -> str:
        """注册工具"""
        self.tools[tool.tool_id] = tool
        
        if handler:
            self.tool_handlers[tool.tool_id] = handler
        
        # 更新分类索引
        if tool.category not in self.tools_by_category:
            self.tools_by_category[tool.category] = []
        self.tools_by_category[tool.category].append(tool.tool_id)
        
        return tool.tool_id
    
    def unregister_tool(self, tool_id: str) -> bool:
        """注销工具"""
        if tool_id not in self.tools:
            return False
        
        tool = self.tools[tool_id]
        
        # 从分类索引移除
        if tool.category in self.tools_by_category:
            self.tools_by_category[tool.category].remove(tool_id)
        
        # 删除工具
        del self.tools[tool_id]
        if tool_id in self.tool_handlers:
            del self.tool_handlers[tool_id]
        
        return True
    
    def get_tool(self, tool_id: str) -> Optional[ToolDefinition]:
        """获取工具定义"""
        return self.tools.get(tool_id)
    
    def list_tools(
        self,
        category: Optional[str] = None,
        cloud_only: Optional[bool] = None
    ) -> List[ToolDefinition]:
        """列出工具"""
        tools = list(self.tools.values())
        
        # 按分类过滤
        if category:
            tools = [t for t in tools if t.category == category]
        
        # 按云端执行过滤
        if cloud_only is not None:
            tools = [t for t in tools if t.cloud_only == cloud_only]
        
        return tools
    
    async def execute_tool(self, request: ToolExecutionRequest) -> ToolExecutionResult:
        """执行工具"""
        start_time = asyncio.get_event_loop().time()
        
        # 检查工具是否存在
        if request.tool_id not in self.tools:
            return ToolExecutionResult(
                tool_id=request.tool_id,
                robot_id=request.robot_id,
                success=False,
                error_message=f"Tool {request.tool_id} not found",
                execution_time_ms=0,
                timestamp=datetime.now()
            )
        
        # 检查是否有处理函数
        if request.tool_id not in self.tool_handlers:
            return ToolExecutionResult(
                tool_id=request.tool_id,
                robot_id=request.robot_id,
                success=False,
                error_message=f"Tool {request.tool_id} has no handler",
                execution_time_ms=0,
                timestamp=datetime.now()
            )
        
        try:
            # 执行工具
            handler = self.tool_handlers[request.tool_id]
            
            # 超时控制
            result = await asyncio.wait_for(
                handler(request.params),
                timeout=request.timeout_ms / 1000
            )
            
            execution_time = (asyncio.get_event_loop().time() - start_time) * 1000
            
            # 更新统计
            self.total_executions += 1
            self.successful_executions += 1
            
            return ToolExecutionResult(
                tool_id=request.tool_id,
                robot_id=request.robot_id,
                success=True,
                result=result,
                execution_time_ms=execution_time,
                timestamp=datetime.now()
            )
        
        except asyncio.TimeoutError:
            execution_time = (asyncio.get_event_loop().time() - start_time) * 1000
            self.total_executions += 1
            self.failed_executions += 1
            
            return ToolExecutionResult(
                tool_id=request.tool_id,
                robot_id=request.robot_id,
                success=False,
                error_message="Tool execution timeout",
                execution_time_ms=execution_time,
                timestamp=datetime.now()
            )
        
        except Exception as e:
            execution_time = (asyncio.get_event_loop().time() - start_time) * 1000
            self.total_executions += 1
            self.failed_executions += 1
            
            return ToolExecutionResult(
                tool_id=request.tool_id,
                robot_id=request.robot_id,
                success=False,
                error_message=str(e),
                execution_time_ms=execution_time,
                timestamp=datetime.now()
            )
    
    def get_statistics(self) -> Dict[str, Any]:
        """获取统计信息"""
        success_rate = (self.successful_executions / max(self.total_executions, 1)) * 100
        
        return {
            "total_tools": len(self.tools),
            "tools_by_category": {
                cat: len(tools) for cat, tools in self.tools_by_category.items()
            },
            "total_executions": self.total_executions,
            "successful_executions": self.successful_executions,
            "failed_executions": self.failed_executions,
            "success_rate": f"{success_rate:.2f}%"
        }
    
    def _register_builtin_tools(self):
        """注册内置云端工具"""
        
        # 1. 天气查询工具
        weather_tool = ToolDefinition(
            tool_id="cloud_get_weather",
            name="获取天气信息",
            description="查询指定城市的天气信息",
            category="cloud",
            parameters=[
                ToolParameter(
                    name="city",
                    type="string",
                    description="城市名称",
                    required=True
                )
            ],
            returns="天气信息（温度、湿度、天气状况）",
            cloud_only=True,
            created_at=datetime.now(),
            updated_at=datetime.now()
        )
        
        async def get_weather(params: Dict[str, Any]) -> Dict[str, Any]:
            # 模拟天气查询
            city = params.get("city", "北京")
            return {
                "city": city,
                "temperature": 20,
                "humidity": 60,
                "condition": "晴天"
            }
        
        self.register_tool(weather_tool, get_weather)
        
        # 2. 路径规划工具
        pathfinding_tool = ToolDefinition(
            tool_id="cloud_pathfinding",
            name="路径规划",
            description="计算从起点到终点的最优路径",
            category="cloud",
            parameters=[
                ToolParameter(
                    name="start",
                    type="object",
                    description="起点坐标 {x, y}",
                    required=True
                ),
                ToolParameter(
                    name="goal",
                    type="object",
                    description="终点坐标 {x, y}",
                    required=True
                ),
                ToolParameter(
                    name="obstacles",
                    type="object",
                    description="障碍物列表",
                    required=False
                )
            ],
            returns="路径点列表",
            cloud_only=True,
            created_at=datetime.now(),
            updated_at=datetime.now()
        )
        
        async def pathfinding(params: Dict[str, Any]) -> Dict[str, Any]:
            # 简单的路径规划（A*算法的简化版）
            start = params.get("start", {"x": 0, "y": 0})
            goal = params.get("goal", {"x": 10, "y": 10})
            
            # 简单直线路径
            path = [start, goal]
            
            return {
                "path": path,
                "distance": ((goal["x"] - start["x"])**2 + (goal["y"] - start["y"])**2)**0.5,
                "steps": len(path)
            }
        
        self.register_tool(pathfinding_tool, pathfinding)
        
        # 3. 图像识别工具
        image_recognition_tool = ToolDefinition(
            tool_id="cloud_image_recognition",
            name="图像识别",
            description="识别图像中的物体",
            category="cloud",
            parameters=[
                ToolParameter(
                    name="image_url",
                    type="string",
                    description="图像URL",
                    required=True
                )
            ],
            returns="识别的物体列表",
            cloud_only=True,
            created_at=datetime.now(),
            updated_at=datetime.now()
        )
        
        async def image_recognition(params: Dict[str, Any]) -> Dict[str, Any]:
            # 模拟图像识别
            return {
                "objects": ["chair", "table", "person"],
                "confidence": 0.95
            }
        
        self.register_tool(image_recognition_tool, image_recognition)
