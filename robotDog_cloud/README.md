# ☁️ RobotDog Cloud - 云端智能服务

**基于FastAPI的机器狗云端数据分析与端云协同服务**

[![Python](https://img.shields.io/badge/Python-3.8+-3776AB.svg)](https://www.python.org/)
[![FastAPI](https://img.shields.io/badge/FastAPI-0.109+-009688.svg)](https://fastapi.tiangolo.com/)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

---

## 📋 项目简介

RobotDog Cloud 是基于 FastAPI 构建的云端服务平台,为 RobotDog 机器狗提供**数据采集、分析、存储**以及**端云协同智能能力**。支持 LLM代理、ReAct任务管理、MCP工具调用、语音识别、视频流处理等核心功能,实现机器狗的云端增强智能。

### 🌟 核心特点

- 🤖 **LLM代理服务** - 为嵌入式设备提供大模型API代理和缓存
- 🔄 **ReAct任务管理** - 云端协同的 ReAct 任务执行与监控
- 🛠️ **MCP工具集成** - Model Context Protocol 工具注册与调用
- 🎤 **语音服务** - ASR语音识别 + TTS语音合成
- 📹 **视频流处理** - 视频流转发、录制、AI分析
- 📊 **数据分析** - 电池趋势、稳定性分析、性能统计
- 💾 **数据存储** - PostgreSQL持久化存储传感器数据
- 🔄 **实时通信** - WebSocket实时数据推送
- 🔧 **OTA升级** - 空中固件升级管理
- 📚 **RAG服务** - 检索增强生成,知识库问答

---

## ✨ 核心功能

### 1️⃣ LLM代理服务 (llm_proxy.py)

**功能亮点**:
- ✅ 统一LLM API接口 (支持通义千问、GPT-4、Claude等)
- ✅ 请求缓存 (减少API调用成本)
- ✅ 请求队列管理 (避免并发限制)
- ✅ 流式响应支持 (SSE)
- ✅ Token计数和成本统计
- ✅ 错误重试机制

**API端点**:
```python
POST /api/llm/chat              # 对话补全
POST /api/llm/vision            # 视觉问答 (图像+文本)
POST /api/llm/stream            # 流式对话
GET  /api/llm/models            # 获取可用模型列表
GET  /api/llm/stats             # 获取使用统计
```

**示例请求**:
```python
{
  "model": "qwen-vl-max",
  "messages": [
    {"role": "user", "content": "这是什么物体?", "image": "<base64>"}
  ],
  "temperature": 0.7,
  "max_tokens": 2000
}
```

### 2️⃣ ReAct任务管理 (react_task_manager.py)

**功能亮点**:
- ✅ 云端ReAct任务执行引擎
- ✅ 任务生命周期管理 (创建/执行/暂停/恢复/取消)
- ✅ 完整思考链记录
- ✅ 任务进度实时同步
- ✅ 支持多机器人并发任务
- ✅ 任务历史查询和回溯

**API端点**:
```python
POST   /api/tasks/create        # 创建新任务
GET    /api/tasks/{task_id}     # 获取任务详情
POST   /api/tasks/{task_id}/execute  # 执行任务
POST   /api/tasks/{task_id}/pause    # 暂停任务
POST   /api/tasks/{task_id}/resume   # 恢复任务
DELETE /api/tasks/{task_id}     # 取消任务
GET    /api/tasks/history       # 任务历史
GET    /api/tasks/{task_id}/thought_chain  # 获取思考链
```

**任务数据模型**:
```python
{
  "task_id": "task_001",
  "robot_id": "dog_001",
  "description": "找到红色的球并拿给我",
  "status": "running",  # pending/running/paused/completed/failed
  "current_step": 5,
  "max_steps": 30,
  "thought_chain": [
    {
      "step": 1,
      "observation": "看到桌子和椅子",
      "reasoning": "没看到红球,需要环顾四周",
      "action": "LOOK_AROUND",
      "result": "发现红球在桌子上"
    },
    // ...
  ],
  "created_at": "2026-01-03T19:00:00Z",
  "updated_at": "2026-01-03T19:05:00Z"
}
```

### 3️⃣ MCP工具服务 (mcp_tools.py)

**功能亮点**:
- ✅ MCP工具注册表 (Tool Registry)
- ✅ 工具Schema定义和验证
- ✅ 工具调用执行引擎
- ✅ 工具调用日志记录
- ✅ 支持同步/异步工具
- ✅ 工具权限管理

**内置工具**:
1. **search_web** - 网络搜索工具
2. **calculate** - 数学计算工具
3. **get_weather** - 天气查询工具
4. **query_database** - 数据库查询工具
5. **execute_python** - Python代码执行工具

**API端点**:
```python
GET  /api/mcp/tools             # 获取工具列表
POST /api/mcp/tools/call        # 调用工具
GET  /api/mcp/tools/{tool_name} # 获取工具详情
POST /api/mcp/tools/register    # 注册新工具
```

**工具调用示例**:
```python
{
  "tool_name": "search_web",
  "parameters": {
    "query": "机器狗控制算法",
    "max_results": 5
  }
}
```

### 4️⃣ 语音服务 (voice_service.py)

**功能亮点**:
- ✅ ASR语音识别 (Whisper API / 阿里云)
- ✅ TTS语音合成 (多种声音选择)
- ✅ 音频格式转换
- ✅ 流式识别支持
- ✅ 说话人识别 (Speaker Diarization)
- ✅ 语音增强和降噪

**API端点**:
```python
POST /api/voice/asr             # 语音识别
POST /api/voice/tts             # 语音合成
POST /api/voice/stream_asr      # 流式识别 (WebSocket)
POST /api/voice/speaker_id      # 说话人识别
```

**ASR请求示例**:
```python
{
  "audio": "<base64>",
  "format": "wav",  # wav/mp3/opus
  "language": "zh",  # zh/en
  "enable_enhancement": true
}
```

**TTS请求示例**:
```python
{
  "text": "你好,我是机器狗",
  "voice": "xiaoyun",  # 声音选择
  "speed": 1.0,        # 语速
  "pitch": 0,          # 音调
  "format": "mp3"      # wav/mp3
}
```

### 5️⃣ 视频流服务 (video_service.py)

**功能亮点**:
- ✅ WebRTC信令服务器
- ✅ 视频流转发和录制
- ✅ AI视频分析 (目标检测、人脸识别)
- ✅ 关键帧提取
- ✅ 视频编码转换
- ✅ 多路视频流管理

**API端点**:
```python
POST /api/video/offer           # WebRTC Offer
POST /api/video/answer          # WebRTC Answer
POST /api/video/ice_candidate   # ICE Candidate
POST /api/video/analyze         # 视频帧分析
GET  /api/video/streams         # 获取活跃视频流
POST /api/video/record/start    # 开始录制
POST /api/video/record/stop     # 停止录制
```

**视频分析示例**:
```python
{
  "frame": "<base64>",
  "tasks": ["object_detection", "face_recognition"],
  "confidence_threshold": 0.5
}

# 响应
{
  "objects": [
    {"class": "person", "confidence": 0.95, "bbox": [100, 200, 300, 400]},
    {"class": "ball", "confidence": 0.87, "bbox": [500, 100, 600, 200]}
  ],
  "faces": [
    {"id": "person_001", "confidence": 0.92, "bbox": [150, 220, 250, 320]}
  ]
}
```

### 6️⃣ 数据分析服务 (analytics.py)

**功能亮点**:
- ✅ 电池趋势预测和耗尽时间估算
- ✅ IMU稳定性分析和抖动检测
- ✅ 指令成功率和响应时间统计
- ✅ 使用模式分析 (活跃时段、高频动作)
- ✅ 异常检测和告警
- ✅ 性能评分

**API端点**:
```python
GET /api/analytics/{robot_id}/battery     # 电池分析
GET /api/analytics/{robot_id}/stability   # 稳定性分析
GET /api/analytics/{robot_id}/performance # 性能分析
GET /api/analytics/{robot_id}/usage       # 使用模式分析
GET /api/analytics/{robot_id}/anomalies   # 异常检测
GET /api/analytics/{robot_id}/score       # 性能评分
```

**电池分析响应示例**:
```python
{
  "current_battery": 0.65,
  "average_discharge_rate": 0.02,  # %/min
  "estimated_time_remaining": 32,   # minutes
  "health_score": 0.85,
  "trend": "decreasing",
  "prediction": {
    "10min": 0.45,
    "30min": 0.05,
    "depletion_time": "2026-01-03T20:32:00Z"
  }
}
```

### 7️⃣ OTA升级服务 (ota_service.py)

**功能亮点**:
- ✅ 固件版本管理
- ✅ 分段上传大文件
- ✅ 增量更新支持
- ✅ 回滚机制
- ✅ 升级进度追踪
- ✅ 批量升级管理

**API端点**:
```python
POST /api/ota/firmware/upload   # 上传固件
GET  /api/ota/firmware/list     # 固件列表
POST /api/ota/update/start      # 开始升级
GET  /api/ota/update/status     # 升级状态
POST /api/ota/update/rollback   # 回滚
```

### 8️⃣ RAG服务 (rag_service.py)

**功能亮点**:
- ✅ 文档上传和向量化
- ✅ 语义检索 (Vector Search)
- ✅ 知识库问答
- ✅ 上下文增强
- ✅ 多模态RAG (文本+图像)

**API端点**:
```python
POST /api/rag/documents/upload  # 上传文档
POST /api/rag/query             # RAG查询
GET  /api/rag/documents         # 文档列表
DELETE /api/rag/documents/{id}  # 删除文档
```

---

## 🏗️ 技术架构

### 技术栈

| 类别 | 技术方案 |
|------|---------|
| **Web框架** | FastAPI 0.109 |
| **ASGI服务器** | Uvicorn |
| **数据库** | PostgreSQL + SQLAlchemy ORM |
| **缓存** | Redis |
| **消息队列** | Celery + RabbitMQ |
| **向量数据库** | Milvus / Faiss |
| **数据分析** | pandas, numpy, scikit-learn |
| **视频处理** | OpenCV, FFmpeg |
| **实时通信** | WebSocket |
| **监控** | Prometheus + Grafana |

### 系统架构

```
┌─────────────────────────────────────────────────────────┐
│                    RobotDog Cloud                        │
└─────────────────────────────────────────────────────────┘
                          │
        ┌─────────────────┼─────────────────┐
        │                 │                 │
   ┌────▼────┐      ┌─────▼─────┐    ┌─────▼──────┐
   │ FastAPI │      │PostgreSQL │    │   Redis    │
   │  Server │◄────►│ Database  │    │   Cache    │
   └─────────┘      └───────────┘    └────────────┘
        │
        ├─────► LLM Proxy (代理层)
        │       ├─ 通义千问 API
        │       ├─ OpenAI API
        │       └─ 请求缓存
        │
        ├─────► ReAct Task Manager (任务管理)
        │       ├─ 任务队列
        │       ├─ 执行引擎
        │       └─ 状态同步
        │
        ├─────► MCP Tools (工具服务)
        │       ├─ Web Search
        │       ├─ Calculator
        │       └─ Custom Tools
        │
        ├─────► Voice Service (语音服务)
        │       ├─ ASR (Whisper)
        │       └─ TTS (阿里云)
        │
        ├─────► Video Service (视频服务)
        │       ├─ WebRTC Signaling
        │       ├─ Video Analysis (YOLOv8)
        │       └─ Recording
        │
        ├─────► Analytics (数据分析)
        │       ├─ Battery Prediction
        │       ├─ Stability Analysis
        │       └─ Anomaly Detection
        │
        ├─────► OTA Manager (固件升级)
        │       └─ Firmware Distribution
        │
        └─────► RAG Service (知识库)
                ├─ Vector DB (Milvus)
                └─ LLM Integration
```

---

## 🚀 快速开始

### 前置条件

- Python 3.8 或更高版本
- PostgreSQL 13+ (或使用SQLite开发)
- Redis (可选,用于缓存)

### 安装步骤

#### 1. 克隆项目

```bash
git clone <repository-url>
cd robotDog/robotDog_cloud
```

#### 2. 创建虚拟环境

```bash
# 使用 venv
python -m venv venv
source venv/bin/activate  # Linux/macOS
# venv\Scripts\activate   # Windows

# 或使用 conda
conda create -n robotdog python=3.8
conda activate robotdog
```

#### 3. 安装依赖

```bash
pip install -r requirements.txt
```

**requirements.txt 主要依赖**:
```txt
fastapi==0.109.0
uvicorn[standard]==0.27.0
sqlalchemy==2.0.25
psycopg2-binary==2.9.9
redis==5.0.1
celery==5.3.4
pandas==2.0.3
numpy==1.24.3
scikit-learn==1.3.2
opencv-python==4.8.1.78
openai==1.10.0
python-multipart==0.0.6
websockets==12.0
aiohttp==3.9.1
pydantic==2.5.3
python-jose[cryptography]==3.3.0
passlib[bcrypt]==1.7.4
```

#### 4. 配置数据库

**选项A: PostgreSQL** (生产环境推荐)

```bash
# 创建数据库
createdb robotdog

# 配置环境变量
export DATABASE_URL="postgresql://user:password@localhost:5432/robotdog"
```

**选项B: SQLite** (开发环境)

编辑 `database.py`:
```python
DATABASE_URL = "sqlite:///./robotdog.db"
```

#### 5. 初始化数据库

```bash
# 运行数据库迁移 (如果使用 Alembic)
alembic upgrade head

# 或直接创建表
python -c "from database import init_db; init_db()"
```

#### 6. 配置API Key

创建 `.env` 文件:
```bash
# LLM API配置
QWEN_API_KEY=sk-your-dashscope-key
OPENAI_API_KEY=sk-your-openai-key

# 数据库配置
DATABASE_URL=postgresql://user:password@localhost:5432/robotdog

# Redis配置 (可选)
REDIS_URL=redis://localhost:6379/0

# 密钥配置
SECRET_KEY=your-secret-key-here
```

#### 7. 启动服务

```bash
# 开发模式 (自动重载)
uvicorn main:app --reload --host 0.0.0.0 --port 8000

# 生产模式 (多进程)
uvicorn main:app --host 0.0.0.0 --port 8000 --workers 4

# 使用 gunicorn
gunicorn main:app --workers 4 --worker-class uvicorn.workers.UvicornWorker --bind 0.0.0.0:8000
```

#### 8. 访问API文档

- **Swagger UI**: http://localhost:8000/docs
- **ReDoc**: http://localhost:8000/redoc
- **OpenAPI JSON**: http://localhost:8000/openapi.json

---

## 📚 API 端点总览

### 基础端点

```python
GET  /                          # 根路径
GET  /health                    # 健康检查
GET  /metrics                   # Prometheus指标
```

### 机器人管理

```python
POST   /api/robots/register     # 注册机器人
GET    /api/robots              # 获取所有机器人
GET    /api/robots/{robot_id}   # 获取单个机器人
PUT    /api/robots/{robot_id}   # 更新机器人信息
DELETE /api/robots/{robot_id}   # 删除机器人
```

### 数据上传

```python
POST /api/sensors/upload        # 批量上传传感器数据
POST /api/commands/log          # 记录指令日志
POST /api/telemetry/upload      # 上传遥测数据
```

### 数据查询

```python
GET /api/sensors/{robot_id}     # 查询传感器历史
GET /api/commands/{robot_id}    # 查询指令日志
GET /api/telemetry/{robot_id}   # 查询遥测数据
```

### LLM服务

```python
POST /api/llm/chat              # 对话补全
POST /api/llm/vision            # 视觉问答
POST /api/llm/stream            # 流式对话
GET  /api/llm/models            # 模型列表
GET  /api/llm/stats             # 使用统计
```

### ReAct任务

```python
POST   /api/tasks/create        # 创建任务
GET    /api/tasks/{task_id}     # 获取任务
POST   /api/tasks/{task_id}/execute  # 执行任务
POST   /api/tasks/{task_id}/pause    # 暂停任务
DELETE /api/tasks/{task_id}     # 取消任务
GET    /api/tasks/history       # 任务历史
```

### MCP工具

```python
GET  /api/mcp/tools             # 工具列表
POST /api/mcp/tools/call        # 调用工具
POST /api/mcp/tools/register    # 注册工具
```

### 语音服务

```python
POST /api/voice/asr             # 语音识别
POST /api/voice/tts             # 语音合成
POST /api/voice/stream_asr      # 流式识别
```

### 视频服务

```python
POST /api/video/offer           # WebRTC Offer
POST /api/video/answer          # WebRTC Answer
POST /api/video/analyze         # 视频分析
POST /api/video/record/start    # 开始录制
```

### 数据分析

```python
GET /api/analytics/{robot_id}/battery     # 电池分析
GET /api/analytics/{robot_id}/stability   # 稳定性分析
GET /api/analytics/{robot_id}/performance # 性能分析
GET /api/analytics/{robot_id}/score       # 性能评分
```

### OTA升级

```python
POST /api/ota/firmware/upload   # 上传固件
GET  /api/ota/firmware/list     # 固件列表
POST /api/ota/update/start      # 开始升级
GET  /api/ota/update/status     # 升级状态
```

### RAG服务

```python
POST /api/rag/documents/upload  # 上传文档
POST /api/rag/query             # RAG查询
GET  /api/rag/documents         # 文档列表
```

### WebSocket

```python
WS /ws/{robot_id}               # 实时数据流
WS /ws/voice/stream             # 流式语音识别
```

---

## 📂 项目结构

```
robotDog_cloud/
├── main.py                     # 应用入口,路由注册
├── database.py                 # 数据库连接和模型定义
├── llm_proxy.py                # LLM代理服务
├── react_task_manager.py       # ReAct任务管理
├── mcp_tools.py                # MCP工具服务
├── voice_service.py            # 语音识别和合成
├── video_service.py            # 视频流处理
├── analytics.py                # 数据分析服务
├── ota_service.py              # OTA升级服务
├── rag_service.py              # RAG知识库服务
├── requirements.txt            # Python依赖
├── .env                        # 环境变量配置
├── .gitignore                  # Git忽略文件
├── README.md                   # 本文档
│
├── models/                     # 数据模型
│   ├── robot.py
│   ├── sensor_data.py
│   ├── command_log.py
│   ├── task.py
│   └── firmware.py
│
├── routers/                    # 路由模块
│   ├── robots.py
│   ├── sensors.py
│   ├── tasks.py
│   ├── llm.py
│   └── analytics.py
│
├── services/                   # 业务逻辑服务
│   ├── llm_service.py
│   ├── task_service.py
│   ├── voice_service.py
│   └── video_service.py
│
├── utils/                      # 工具类
│   ├── auth.py                 # 认证
│   ├── cache.py                # 缓存
│   ├── logger.py               # 日志
│   └── helpers.py              # 辅助函数
│
├── tests/                      # 测试
│   ├── test_llm.py
│   ├── test_ota.py
│   ├── test_rag.py
│   ├── test_video.py
│   └── test_voice.py
│
├── docker/                     # Docker配置
│   ├── Dockerfile
│   └── docker-compose.yml
│
└── docs/                       # 文档
    ├── API.md
    ├── DEPLOYMENT.md
    └── ARCHITECTURE.md
```

---

## 🔧 配置说明

### 环境变量 (.env)

```bash
# 应用配置
APP_NAME=RobotDog Cloud
APP_VERSION=1.0.0
DEBUG=false

# 服务器配置
HOST=0.0.0.0
PORT=8000
WORKERS=4

# 数据库配置
DATABASE_URL=postgresql://user:password@localhost:5432/robotdog
DATABASE_POOL_SIZE=10
DATABASE_MAX_OVERFLOW=20

# Redis配置
REDIS_URL=redis://localhost:6379/0
CACHE_EXPIRE_SECONDS=3600

# LLM API配置
QWEN_API_KEY=sk-your-dashscope-key
QWEN_BASE_URL=https://dashscope.aliyuncs.com/compatible-mode/v1
OPENAI_API_KEY=sk-your-openai-key
OPENAI_BASE_URL=https://api.openai.com/v1

# 语音服务配置
ASR_PROVIDER=whisper  # whisper/aliyun
TTS_PROVIDER=aliyun   # aliyun/azure
ALIYUN_ASR_KEY=your-asr-key
ALIYUN_TTS_KEY=your-tts-key

# 向量数据库配置 (RAG)
MILVUS_HOST=localhost
MILVUS_PORT=19530
EMBEDDING_MODEL=text-embedding-ada-002

# 安全配置
SECRET_KEY=your-secret-key-here
ALGORITHM=HS256
ACCESS_TOKEN_EXPIRE_MINUTES=30

# CORS配置
CORS_ORIGINS=["http://localhost:3000", "https://robotdog.example.com"]

# 日志配置
LOG_LEVEL=INFO
LOG_FILE=robotdog.log

# 监控配置
PROMETHEUS_ENABLED=true
METRICS_PATH=/metrics
```

---

## 🐛 调试与测试

### 1. 运行测试

```bash
# 安装测试依赖
pip install pytest pytest-asyncio httpx

# 运行所有测试
pytest

# 运行特定测试
pytest tests/test_llm.py

# 生成覆盖率报告
pytest --cov=. --cov-report=html
```

### 2. 日志查看

```bash
# 实时日志
tail -f robotdog.log

# 过滤特定级别
grep "ERROR" robotdog.log
```

### 3. API测试

**使用 curl**:
```bash
# 健康检查
curl http://localhost:8000/health

# LLM对话
curl -X POST http://localhost:8000/api/llm/chat \
  -H "Content-Type: application/json" \
  -d '{
    "model": "qwen-vl-max",
    "messages": [{"role": "user", "content": "你好"}]
  }'

# 创建任务
curl -X POST http://localhost:8000/api/tasks/create \
  -H "Content-Type: application/json" \
  -d '{
    "robot_id": "dog_001",
    "description": "向前走3米"
  }'
```

**使用 Python requests**:
```python
import requests

# LLM请求
response = requests.post(
    "http://localhost:8000/api/llm/chat",
    json={
        "model": "qwen-vl-max",
        "messages": [{"role": "user", "content": "你好"}]
    }
)
print(response.json())
```

### 4. WebSocket测试

```python
import asyncio
import websockets

async def test_websocket():
    uri = "ws://localhost:8000/ws/dog_001"
    async with websockets.connect(uri) as websocket:
        # 接收实时数据
        while True:
            message = await websocket.recv()
            print(f"收到: {message}")

asyncio.run(test_websocket())
```

---

## 🚀 部署指南

### Docker 部署

**Dockerfile**:
```dockerfile
FROM python:3.8-slim

WORKDIR /app

COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY . .

CMD ["uvicorn", "main:app", "--host", "0.0.0.0", "--port", "8000"]
```

**docker-compose.yml**:
```yaml
version: '3.8'

services:
  app:
    build: .
    ports:
      - "8000:8000"
    environment:
      - DATABASE_URL=postgresql://postgres:password@db:5432/robotdog
      - REDIS_URL=redis://redis:6379/0
    depends_on:
      - db
      - redis

  db:
    image: postgres:13
    environment:
      - POSTGRES_DB=robotdog
      - POSTGRES_PASSWORD=password
    volumes:
      - postgres_data:/var/lib/postgresql/data

  redis:
    image: redis:7
    volumes:
      - redis_data:/data

volumes:
  postgres_data:
  redis_data:
```

**启动**:
```bash
docker-compose up -d
```

### Kubernetes 部署

```yaml
apiVersion: apps/v1
kind: Deployment
metadata:
  name: robotdog-cloud
spec:
  replicas: 3
  selector:
    matchLabels:
      app: robotdog-cloud
  template:
    metadata:
      labels:
        app: robotdog-cloud
    spec:
      containers:
      - name: app
        image: robotdog-cloud:latest
        ports:
        - containerPort: 8000
        env:
        - name: DATABASE_URL
          valueFrom:
            secretKeyRef:
              name: db-secret
              key: url
```

---

## 📊 监控与运维

### Prometheus 指标

```python
# 访问指标端点
GET /metrics

# 示例指标
# HELP http_requests_total Total HTTP requests
# TYPE http_requests_total counter
http_requests_total{method="POST",endpoint="/api/llm/chat"} 1234

# HELP llm_api_latency_seconds LLM API latency
# TYPE llm_api_latency_seconds histogram
llm_api_latency_seconds_bucket{le="1.0"} 100
llm_api_latency_seconds_bucket{le="2.0"} 180
```

### Grafana 仪表盘

推荐监控指标:
- API请求数和延迟
- LLM调用次数和成本
- 数据库连接池状态
- Redis缓存命中率
- WebSocket连接数
- 任务执行成功率

---

## 🤝 贡献指南

欢迎贡献代码、文档或提出建议！

### 贡献流程

1. Fork 本项目
2. 创建特性分支 (`git checkout -b feature/amazing-feature`)
3. 提交更改 (`git commit -m 'Add amazing feature'`)
4. 推送到分支 (`git push origin feature/amazing-feature`)
5. 提交 Pull Request

### 开发规范

- **代码风格**: 遵循 PEP 8
- **类型注解**: 使用 Python 类型提示
- **文档**: 公开API需要文档注释
- **测试**: 新功能需要单元测试

---

## 📄 许可证

本项目采用 [MIT License](LICENSE) 开源许可证。

---

## 🙏 致谢

### 开源项目

- [FastAPI](https://fastapi.tiangolo.com/) - 现代Python Web框架
- [SQLAlchemy](https://www.sqlalchemy.org/) - Python SQL工具包
- [Uvicorn](https://www.uvicorn.org/) - ASGI服务器
- [通义千问](https://dashscope.aliyuncs.com/) - 阿里云大模型服务

---

<div align="center">

**云端赋能,让机器狗更智能!** ☁️🤖

Made with ❤️ by RobotDog Team

</div>
