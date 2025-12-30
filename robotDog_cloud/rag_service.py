"""
RAG (Retrieval-Augmented Generation) 知识库服务
支持文档索引、向量检索和知识增强
"""

from typing import List, Dict, Any, Optional, Tuple
from pydantic import BaseModel
from datetime import datetime
import hashlib
import json
import numpy as np
from collections import defaultdict
import asyncio


# ============ 数据模型 ============

class Document(BaseModel):
    """文档模型"""
    doc_id: str
    title: str
    content: str
    metadata: Dict[str, Any] = {}
    category: str = "general"
    tags: List[str] = []
    created_at: datetime = datetime.now()
    updated_at: datetime = datetime.now()


class DocumentChunk(BaseModel):
    """文档分块"""
    chunk_id: str
    doc_id: str
    content: str
    chunk_index: int
    embedding: Optional[List[float]] = None
    metadata: Dict[str, Any] = {}


class SearchQuery(BaseModel):
    """检索查询"""
    query: str
    top_k: int = 5
    category: Optional[str] = None
    tags: Optional[List[str]] = None
    min_score: float = 0.0


class SearchResult(BaseModel):
    """检索结果"""
    chunk_id: str
    doc_id: str
    content: str
    score: float
    metadata: Dict[str, Any]


class RAGContext(BaseModel):
    """RAG 上下文"""
    query: str
    retrieved_docs: List[SearchResult]
    context_text: str
    total_chunks: int


# ============ 向量数据库（简化版，生产环境使用 Milvus/Qdrant）============

class VectorDatabase:
    """向量数据库（内存版本）"""
    
    def __init__(self, embedding_dim: int = 768):
        self.embedding_dim = embedding_dim
        self.vectors: Dict[str, np.ndarray] = {}
        self.metadata: Dict[str, Dict[str, Any]] = {}
        self.index_to_id: List[str] = []
        self.id_to_index: Dict[str, int] = {}
    
    def add_vector(self, vector_id: str, vector: np.ndarray, metadata: Dict[str, Any]):
        """添加向量"""
        if len(vector) != self.embedding_dim:
            raise ValueError(f"Vector dimension mismatch: expected {self.embedding_dim}, got {len(vector)}")
        
        self.vectors[vector_id] = vector
        self.metadata[vector_id] = metadata
        
        if vector_id not in self.id_to_index:
            idx = len(self.index_to_id)
            self.index_to_id.append(vector_id)
            self.id_to_index[vector_id] = idx
    
    def search(
        self,
        query_vector: np.ndarray,
        top_k: int = 5,
        filter_func: Optional[callable] = None
    ) -> List[Tuple[str, float]]:
        """向量检索（余弦相似度）"""
        if len(self.vectors) == 0:
            return []
        
        # 归一化查询向量
        query_norm = query_vector / (np.linalg.norm(query_vector) + 1e-8)
        
        results = []
        for vec_id, vec in self.vectors.items():
            # 应用过滤
            if filter_func and not filter_func(self.metadata[vec_id]):
                continue
            
            # 计算余弦相似度
            vec_norm = vec / (np.linalg.norm(vec) + 1e-8)
            similarity = float(np.dot(query_norm, vec_norm))
            
            results.append((vec_id, similarity))
        
        # 排序并返回 top_k
        results.sort(key=lambda x: x[1], reverse=True)
        return results[:top_k]
    
    def delete_vector(self, vector_id: str) -> bool:
        """删除向量"""
        if vector_id in self.vectors:
            del self.vectors[vector_id]
            del self.metadata[vector_id]
            
            idx = self.id_to_index[vector_id]
            del self.id_to_index[vector_id]
            self.index_to_id.pop(idx)
            
            # 重建索引
            self.index_to_id = [vid for vid in self.index_to_id if vid in self.vectors]
            self.id_to_index = {vid: idx for idx, vid in enumerate(self.index_to_id)}
            
            return True
        return False
    
    def get_stats(self) -> Dict[str, Any]:
        """获取统计信息"""
        return {
            "total_vectors": len(self.vectors),
            "embedding_dim": self.embedding_dim,
            "categories": self._count_by_key("category"),
            "avg_vector_norm": float(np.mean([np.linalg.norm(v) for v in self.vectors.values()])) if self.vectors else 0.0
        }
    
    def _count_by_key(self, key: str) -> Dict[str, int]:
        counts = defaultdict(int)
        for meta in self.metadata.values():
            if key in meta:
                counts[meta[key]] += 1
        return dict(counts)


# ============ 文本分块器 ============

class TextChunker:
    """文本分块器"""
    
    def __init__(self, chunk_size: int = 500, chunk_overlap: int = 50):
        self.chunk_size = chunk_size
        self.chunk_overlap = chunk_overlap
    
    def chunk_text(self, text: str, doc_id: str) -> List[DocumentChunk]:
        """将文本分割成块"""
        chunks = []
        
        # 按句子分割（简化版）
        sentences = self._split_sentences(text)
        
        current_chunk = []
        current_length = 0
        chunk_index = 0
        
        for sentence in sentences:
            sentence_length = len(sentence)
            
            if current_length + sentence_length > self.chunk_size and current_chunk:
                # 保存当前块
                chunk_content = " ".join(current_chunk)
                chunk_id = self._generate_chunk_id(doc_id, chunk_index)
                
                chunks.append(DocumentChunk(
                    chunk_id=chunk_id,
                    doc_id=doc_id,
                    content=chunk_content,
                    chunk_index=chunk_index
                ))
                
                # 重叠处理
                overlap_sentences = current_chunk[-2:] if len(current_chunk) >= 2 else current_chunk
                current_chunk = overlap_sentences
                current_length = sum(len(s) for s in current_chunk)
                chunk_index += 1
            
            current_chunk.append(sentence)
            current_length += sentence_length
        
        # 最后一块
        if current_chunk:
            chunk_content = " ".join(current_chunk)
            chunk_id = self._generate_chunk_id(doc_id, chunk_index)
            
            chunks.append(DocumentChunk(
                chunk_id=chunk_id,
                doc_id=doc_id,
                content=chunk_content,
                chunk_index=chunk_index
            ))
        
        return chunks
    
    def _split_sentences(self, text: str) -> List[str]:
        """分割句子（简化版）"""
        # 按中英文句号、问号、感叹号分割
        import re
        sentences = re.split(r'[。！？!?]+', text)
        return [s.strip() for s in sentences if s.strip()]
    
    def _generate_chunk_id(self, doc_id: str, chunk_index: int) -> str:
        """生成块ID"""
        return f"{doc_id}_chunk_{chunk_index}"


# ============ 嵌入生成器（Mock版本，生产环境使用真实模型）============

class EmbeddingGenerator:
    """嵌入向量生成器（Mock版本）"""
    
    def __init__(self, embedding_dim: int = 768):
        self.embedding_dim = embedding_dim
        self.cache: Dict[str, np.ndarray] = {}
    
    async def generate_embedding(self, text: str) -> np.ndarray:
        """生成文本嵌入"""
        # 检查缓存
        text_hash = hashlib.md5(text.encode()).hexdigest()
        if text_hash in self.cache:
            return self.cache[text_hash]
        
        # Mock: 基于文本哈希生成伪随机向量
        # 生产环境应调用真实的 Embedding API（如 OpenAI, Sentence-Transformers）
        np.random.seed(int(text_hash[:8], 16))
        embedding = np.random.randn(self.embedding_dim)
        
        # 归一化
        embedding = embedding / (np.linalg.norm(embedding) + 1e-8)
        
        # 加入文本特征（简化）
        text_features = self._extract_text_features(text)
        embedding[:len(text_features)] += text_features
        embedding = embedding / (np.linalg.norm(embedding) + 1e-8)
        
        self.cache[text_hash] = embedding
        return embedding
    
    def _extract_text_features(self, text: str) -> np.ndarray:
        """提取文本特征"""
        features = []
        
        # 长度特征
        features.append(len(text) / 1000.0)
        
        # 字符频率特征（简化）
        features.append(text.count('机器人') / max(len(text), 1))
        features.append(text.count('运动') / max(len(text), 1))
        features.append(text.count('控制') / max(len(text), 1))
        
        return np.array(features[:self.embedding_dim])


# ============ RAG 服务 ============

class RAGService:
    """RAG 知识库服务"""
    
    def __init__(self, embedding_dim: int = 768):
        self.vector_db = VectorDatabase(embedding_dim=embedding_dim)
        self.text_chunker = TextChunker(chunk_size=500, chunk_overlap=50)
        self.embedding_generator = EmbeddingGenerator(embedding_dim=embedding_dim)
        
        self.documents: Dict[str, Document] = {}
        self.chunks: Dict[str, DocumentChunk] = {}
        
        # 统计
        self.total_queries = 0
        self.total_documents = 0
        self.total_chunks = 0
    
    async def add_document(self, document: Document) -> Dict[str, Any]:
        """添加文档到知识库"""
        # 文本分块
        chunks = self.text_chunker.chunk_text(document.content, document.doc_id)
        
        # 为每个块生成嵌入
        for chunk in chunks:
            embedding = await self.embedding_generator.generate_embedding(chunk.content)
            chunk.embedding = embedding.tolist()
            
            # 添加到向量数据库
            self.vector_db.add_vector(
                vector_id=chunk.chunk_id,
                vector=embedding,
                metadata={
                    "doc_id": document.doc_id,
                    "title": document.title,
                    "category": document.category,
                    "tags": document.tags,
                    "chunk_index": chunk.chunk_index
                }
            )
            
            self.chunks[chunk.chunk_id] = chunk
        
        # 保存文档
        self.documents[document.doc_id] = document
        
        # 更新统计
        self.total_documents += 1
        self.total_chunks += len(chunks)
        
        return {
            "doc_id": document.doc_id,
            "chunks_created": len(chunks),
            "status": "success"
        }
    
    async def search(self, query: SearchQuery) -> List[SearchResult]:
        """检索相关文档"""
        self.total_queries += 1
        
        # 生成查询嵌入
        query_embedding = await self.embedding_generator.generate_embedding(query.query)
        
        # 构造过滤函数
        def filter_func(metadata: Dict[str, Any]) -> bool:
            if query.category and metadata.get("category") != query.category:
                return False
            if query.tags:
                meta_tags = metadata.get("tags", [])
                if not any(tag in meta_tags for tag in query.tags):
                    return False
            return True
        
        # 向量检索
        results = self.vector_db.search(
            query_vector=query_embedding,
            top_k=query.top_k,
            filter_func=filter_func if (query.category or query.tags) else None
        )
        
        # 构造搜索结果
        search_results = []
        for chunk_id, score in results:
            if score < query.min_score:
                continue
            
            chunk = self.chunks.get(chunk_id)
            if not chunk:
                continue
            
            search_results.append(SearchResult(
                chunk_id=chunk_id,
                doc_id=chunk.doc_id,
                content=chunk.content,
                score=score,
                metadata=self.vector_db.metadata[chunk_id]
            ))
        
        return search_results
    
    async def build_rag_context(self, query: str, top_k: int = 5) -> RAGContext:
        """构建 RAG 上下文"""
        search_query = SearchQuery(query=query, top_k=top_k)
        results = await self.search(search_query)
        
        # 构造上下文文本
        context_parts = []
        for idx, result in enumerate(results, 1):
            doc = self.documents.get(result.doc_id)
            title = doc.title if doc else "Unknown"
            
            context_parts.append(
                f"[文档{idx}: {title}]\n{result.content}\n(相关度: {result.score:.2f})"
            )
        
        context_text = "\n\n".join(context_parts)
        
        return RAGContext(
            query=query,
            retrieved_docs=results,
            context_text=context_text,
            total_chunks=len(results)
        )
    
    def delete_document(self, doc_id: str) -> bool:
        """删除文档"""
        if doc_id not in self.documents:
            return False
        
        # 删除所有相关的块
        chunks_to_delete = [
            chunk_id for chunk_id, chunk in self.chunks.items()
            if chunk.doc_id == doc_id
        ]
        
        for chunk_id in chunks_to_delete:
            self.vector_db.delete_vector(chunk_id)
            del self.chunks[chunk_id]
            self.total_chunks -= 1
        
        del self.documents[doc_id]
        self.total_documents -= 1
        
        return True
    
    def get_document(self, doc_id: str) -> Optional[Document]:
        """获取文档"""
        return self.documents.get(doc_id)
    
    def list_documents(
        self,
        category: Optional[str] = None,
        tags: Optional[List[str]] = None,
        limit: int = 50
    ) -> List[Document]:
        """列出文档"""
        docs = list(self.documents.values())
        
        # 过滤
        if category:
            docs = [d for d in docs if d.category == category]
        if tags:
            docs = [d for d in docs if any(tag in d.tags for tag in tags)]
        
        # 排序（按更新时间）
        docs.sort(key=lambda d: d.updated_at, reverse=True)
        
        return docs[:limit]
    
    def get_statistics(self) -> Dict[str, Any]:
        """获取统计信息"""
        return {
            "total_documents": self.total_documents,
            "total_chunks": self.total_chunks,
            "total_queries": self.total_queries,
            "categories": self._count_categories(),
            "avg_chunks_per_doc": self.total_chunks / max(self.total_documents, 1),
            "vector_db_stats": self.vector_db.get_stats()
        }
    
    def _count_categories(self) -> Dict[str, int]:
        counts = defaultdict(int)
        for doc in self.documents.values():
            counts[doc.category] += 1
        return dict(counts)
    
    async def initialize_knowledge_base(self):
        """初始化知识库（添加默认文档）"""
        # 添加机器人操作手册
        await self.add_document(Document(
            doc_id="manual_basic_control",
            title="基础运动控制手册",
            content="""
            机器人基础运动控制说明：
            
            1. walk方法：控制机器人前进、后退和横向移动
               - speed参数：范围-1.0到1.0，正值前进，负值后退
               - direction参数：范围-1.0到1.0，0为直行，正值右偏，负值左偏
            
            2. turn方法：控制机器人原地转向
               - rate参数：范围-1.0到1.0，正值右转，负值左转
            
            3. stop方法：立即停止所有运动
            
            4. 姿态控制：
               - set_pose方法可调整机器人身体姿态
               - pitch、roll、yaw参数控制俯仰、横滚、偏航角度
            
            注意事项：
            - 电池电量低于20%时应停止高强度运动
            - 在倾斜角度超过30度时会自动触发平衡保护
            - 碰撞检测启用时会自动规避障碍物
            """,
            category="manual",
            tags=["运动控制", "基础操作", "walk", "turn"]
        ))
        
        await self.add_document(Document(
            doc_id="manual_sensors",
            title="传感器数据说明",
            content="""
            机器人传感器系统：
            
            1. IMU惯性测量单元
               - 提供pitch（俯仰）、roll（横滚）、yaw（偏航）角度
               - 采样频率：100Hz
               - 精度：±0.5度
            
            2. 电池监控
               - battery字段显示剩余电量百分比
               - 低于20%会发出警告
               - 低于10%进入省电模式
            
            3. 温度传感器
               - 监控电机和电池温度
               - 超过60°C会降低性能
               - 超过80°C自动关机保护
            
            4. 摄像头
               - 分辨率：640x480
               - 帧率：30fps
               - 支持物体识别和颜色检测
            """,
            category="manual",
            tags=["传感器", "IMU", "电池", "摄像头"]
        ))
        
        await self.add_document(Document(
            doc_id="troubleshooting_common",
            title="常见问题排查",
            content="""
            常见问题及解决方案：
            
            1. 机器人无法移动
               - 检查电池电量是否充足
               - 确认舵机连接是否正常
               - 检查是否处于省电模式
            
            2. 动作执行失败
               - 确认参数范围是否正确（walk/turn参数应在-1.0到1.0）
               - 检查是否有碰撞保护触发
               - 查看错误日志获取详细信息
            
            3. WiFi连接不稳定
               - 确保路由器信号强度足够
               - 尝试重启WiFi模块
               - 检查是否有信道干扰
            
            4. 语音识别不准确
               - 在安静环境下使用
               - 保持麦克风清洁
               - 说话清晰且语速适中
            """,
            category="troubleshooting",
            tags=["问题排查", "常见错误", "解决方案"]
        ))
        
        return {"status": "success", "docs_added": 3}
