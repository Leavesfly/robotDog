from fastapi import FastAPI, WebSocket, WebSocketDisconnect, HTTPException
from fastapi.middleware.cors import CORSMiddleware
from pydantic import BaseModel
from typing import Optional, List, Dict, Any
from datetime import datetime
import json
import asyncio
from collections import defaultdict
import os

# 导入 LLM 代理服务
from llm_proxy import LLMProxyService, LLMChatRequest, LLMVisionRequest

# 导入 ReAct 任务管理
from react_task_manager import (
    ReActTaskManager, TaskExecution, ReActStep,
    Observation, Thought, Action, TaskTemplate
)

# 导入语音服务
from voice_service import (
    VoiceServiceManager, ASRConfig, TTSConfig, ASRResult
)

# 导入 MCP Tools
from mcp_tools import (
    MCPToolRegistry, ToolDefinition, ToolExecutionRequest, ToolParameter
)

# 导入 RAG 服务
from rag_service import (
    RAGService, Document, SearchQuery, SearchResult, RAGContext
)

# 导入 OTA 服务
from ota_service import (
    OTAService, FirmwareVersion, UpgradeTask, RobotFirmwareInfo,
    UpgradePolicy, FirmwareType, ReleaseChannel, UpgradeStatus
)

# 导入视频服务
from video_service import (
    VideoService, VideoClip, VideoEvent, VideoStream, VideoSearchQuery,
    VideoFormat, VideoQuality, EventType
)

# 初始化FastAPI
app = FastAPI(
    title="Robot Dog Cloud Service",
    description="云端数据分析与管理服务",
    version="1.0.0"
)

# CORS配置
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

# ============ 数据模型 ============

class RobotInfo(BaseModel):
    robot_id: str
    name: str
    model: str
    firmware_version: str
    last_seen: datetime
    run_mode: Optional[str] = "ONLINE_FULL"  # 运行模式：ONLINE_FULL / ONLINE_DEGRADED / OFFLINE_SAFE
    mode_updated_at: Optional[datetime] = None  # 模式更新时间

class SensorData(BaseModel):
    robot_id: str
    timestamp: datetime
    battery: float
    pitch: float
    roll: float
    yaw: float
    temperature: Optional[float] = None
    current: Optional[float] = None

class TelemetryData(BaseModel):
    robot_id: str
    timestamp: datetime
    location: Optional[Dict[str, float]] = None  # {x, y, z}
    velocity: Optional[Dict[str, float]] = None
    state: str

class RobotObservation(BaseModel):
    """机器人统一观测模型（整合 SensorData + TelemetryData）"""
    robot_id: str
    timestamp: datetime
    task_id: Optional[str] = None  # 当前执行的任务ID
    state: Optional[str] = None  # standing / walking / sitting
    battery: float
    imu: Optional[Dict[str, float]] = None  # {pitch, roll, yaw}
    temperature: Optional[float] = None
    current: Optional[float] = None
    location: Optional[Dict[str, float]] = None  # {x, y, z}
    velocity: Optional[Dict[str, float]] = None  # {vx, vy, vz}
    
    # 向下兼容：可以直接转换为 SensorData
    def to_sensor_data(self) -> SensorData:
        return SensorData(
            robot_id=self.robot_id,
            timestamp=self.timestamp,
            battery=self.battery,
            pitch=self.imu.get('pitch', 0.0) if self.imu else 0.0,
            roll=self.imu.get('roll', 0.0) if self.imu else 0.0,
            yaw=self.imu.get('yaw', 0.0) if self.imu else 0.0,
            temperature=self.temperature,
            current=self.current
        )
    
    def to_telemetry_data(self) -> TelemetryData:
        return TelemetryData(
            robot_id=self.robot_id,
            timestamp=self.timestamp,
            location=self.location,
            velocity=self.velocity,
            state=self.state or "unknown"
        )

class CommandLog(BaseModel):
    robot_id: str
    timestamp: datetime
    command: str
    params: Optional[Dict[str, Any]] = None
    success: bool
    response_time_ms: int

class RobotEvent(BaseModel):
    """统一事件模型"""
    event_id: str  # 事件ID
    robot_id: str
    task_id: Optional[str] = None
    action_id: Optional[str] = None
    type: str  # 事件类型：ROBOT_STATE_UPDATE / TASK_CREATED / ACTION_COMPLETED / ALERT_* 等
    timestamp: datetime
    payload: Dict[str, Any]  # 事件载荷

# ============ 内存存储（生产环境应使用数据库）============

robots: Dict[str, RobotInfo] = {}
sensor_history: Dict[str, List[SensorData]] = defaultdict(list)
command_logs: Dict[str, List[CommandLog]] = defaultdict(list)
telemetry_history: Dict[str, List[TelemetryData]] = defaultdict(list)
event_history: Dict[str, List[RobotEvent]] = defaultdict(list)  # 事件历史

# WebSocket连接管理
class ConnectionManager:
    def __init__(self):
        self.active_connections: Dict[str, WebSocket] = {}

    async def connect(self, robot_id: str, websocket: WebSocket):
        await websocket.accept()
        self.active_connections[robot_id] = websocket

    def disconnect(self, robot_id: str):
        if robot_id in self.active_connections:
            del self.active_connections[robot_id]

    async def send_personal_message(self, message: str, robot_id: str):
        if robot_id in self.active_connections:
            await self.active_connections[robot_id].send_text(message)

    async def broadcast(self, message: str):
        for connection in self.active_connections.values():
            await connection.send_text(message)

manager = ConnectionManager()

# 初始化 LLM 代理服务
LLM_API_KEY = os.getenv("LLM_API_KEY", "sk-your-api-key")
LLM_BASE_URL = os.getenv("LLM_BASE_URL", "https://dashscope.aliyuncs.com/compatible-mode/v1")
llm_proxy = LLMProxyService(api_key=LLM_API_KEY, base_url=LLM_BASE_URL)

# 初始化 ReAct 任务管理器
task_manager = ReActTaskManager()

# 初始化语音服务管理器
voice_manager = VoiceServiceManager()
tts_config = TTSConfig(
    provider="aliyun",
    app_key=os.getenv("TTS_APP_KEY", ""),
    voice="xiaoyun"
)
voice_manager.init_tts(tts_config)

# 初始化 MCP 工具注册表
mcp_registry = MCPToolRegistry()

# 初始化 RAG 服务
rag_service = RAGService(embedding_dim=768)

# 初始化 OTA 服务
ota_service = OTAService(storage_path="./firmware_storage")

# 初始化视频服务
video_service = VideoService(storage_path="./video_storage")

# ============ API端点 ============

@app.get("/")
async def root():
    return {
        "service": "Robot Dog Cloud Service",
        "version": "1.0.0",
        "status": "running"
    }

# 机器人注册
@app.post("/api/robots/register")
async def register_robot(robot: RobotInfo):
    robots[robot.robot_id] = robot
    return {"status": "success", "robot_id": robot.robot_id}

# 获取所有机器人
@app.get("/api/robots")
async def get_robots():
    return {"robots": list(robots.values())}

# 获取单个机器人信息
@app.get("/api/robots/{robot_id}")
async def get_robot(robot_id: str):
    if robot_id not in robots:
        raise HTTPException(status_code=404, detail="Robot not found")
    return robots[robot_id]

# 上传传感器数据
@app.post("/api/sensors/upload")
async def upload_sensor_data(data: SensorData):
    sensor_history[data.robot_id].append(data)
    
    # 限制历史记录长度
    if len(sensor_history[data.robot_id]) > 10000:
        sensor_history[data.robot_id] = sensor_history[data.robot_id][-10000:]
    
    # 广播给监听的客户端
    await manager.broadcast(json.dumps({
        "type": "sensor_update",
        "robot_id": data.robot_id,
        "data": data.dict()
    }))
    
    return {"status": "success"}

# 上传统一观测数据（新接口）
@app.post("/api/observations/upload")
async def upload_observation(obs: RobotObservation):
    """接收机器人的统一观测数据，自动转换为 SensorData 和 TelemetryData"""
    # 转换为 SensorData 存储
    sensor_data = obs.to_sensor_data()
    sensor_history[obs.robot_id].append(sensor_data)
    if len(sensor_history[obs.robot_id]) > 10000:
        sensor_history[obs.robot_id] = sensor_history[obs.robot_id][-10000:]
    
    # 转换为 TelemetryData 存储
    telemetry_data = obs.to_telemetry_data()
    telemetry_history[obs.robot_id].append(telemetry_data)
    if len(telemetry_history[obs.robot_id]) > 5000:
        telemetry_history[obs.robot_id] = telemetry_history[obs.robot_id][-5000:]
    
    # 广播给监听的客户端
    await manager.broadcast(json.dumps({
        "type": "observation_update",
        "robot_id": obs.robot_id,
        "data": obs.dict()
    }))
    
    return {"status": "success"}

# 获取传感器历史数据
@app.get("/api/sensors/{robot_id}")
async def get_sensor_history(
    robot_id: str,
    limit: int = 100,
    start_time: Optional[datetime] = None,
    end_time: Optional[datetime] = None
):
    if robot_id not in sensor_history:
        return {"data": []}
    
    data = sensor_history[robot_id]
    
    # 时间过滤
    if start_time:
        data = [d for d in data if d.timestamp >= start_time]
    if end_time:
        data = [d for d in data if d.timestamp <= end_time]
    
    # 限制返回数量
    data = data[-limit:]
    
    return {"data": [d.dict() for d in data]}

# 记录命令日志
@app.post("/api/commands/log")
async def log_command(log: CommandLog):
    command_logs[log.robot_id].append(log)
    
    # 限制历史记录
    if len(command_logs[log.robot_id]) > 1000:
        command_logs[log.robot_id] = command_logs[log.robot_id][-1000:]
    
    return {"status": "success"}

# 获取命令日志
@app.get("/api/commands/{robot_id}")
async def get_command_logs(robot_id: str, limit: int = 50):
    if robot_id not in command_logs:
        return {"logs": []}
    
    logs = command_logs[robot_id][-limit:]
    return {"logs": [log.dict() for log in logs]}

# 上传遥测数据
@app.post("/api/telemetry/upload")
async def upload_telemetry(data: TelemetryData):
    telemetry_history[data.robot_id].append(data)
    
    if len(telemetry_history[data.robot_id]) > 5000:
        telemetry_history[data.robot_id] = telemetry_history[data.robot_id][-5000:]
    
    return {"status": "success"}

# 上传事件（新接口）
@app.post("/api/events/upload")
async def upload_event(event: RobotEvent):
    """接收机器人上报的事件并广播"""
    event_history[event.robot_id].append(event)
    if len(event_history[event.robot_id]) > 1000:
        event_history[event.robot_id] = event_history[event.robot_id][-1000:]
    
    # 广播事件
    await manager.broadcast(json.dumps({
        "type": "robot_event",
        "event": event.dict()
    }))
    
    return {"status": "success"}

# 获取事件历史
@app.get("/api/events/{robot_id}")
async def get_event_history(robot_id: str, limit: int = 100):
    if robot_id not in event_history:
        return {"events": []}
    
    events = event_history[robot_id][-limit:]
    return {"events": [e.dict() for e in events]}

# 更新机器人运行模式
@app.post("/api/robots/{robot_id}/mode")
async def update_robot_mode(robot_id: str, mode: str):
    """更新机器人的运行模式"""
    if robot_id not in robots:
        raise HTTPException(status_code=404, detail="Robot not found")
    
    if mode not in ["ONLINE_FULL", "ONLINE_DEGRADED", "OFFLINE_SAFE"]:
        raise HTTPException(status_code=400, detail="Invalid mode")
    
    robots[robot_id].run_mode = mode
    robots[robot_id].mode_updated_at = datetime.utcnow()
    
    # 广播模式变更事件
    event = RobotEvent(
        event_id=f"evt_{datetime.utcnow().strftime('%Y%m%dT%H%M%SZ')}_{robot_id}",
        robot_id=robot_id,
        task_id=None,
        action_id=None,
        type="MODE_CHANGED",
        timestamp=datetime.utcnow(),
        payload={"mode": mode}
    )
    await manager.broadcast(json.dumps({"type": "robot_event", "event": event.dict()}))
    
    return {"status": "success", "mode": mode}

# 获取遥测数据
@app.get("/api/telemetry/{robot_id}")
async def get_telemetry(robot_id: str, limit: int = 100):
    if robot_id not in telemetry_history:
        return {"data": []}
    
    data = telemetry_history[robot_id][-limit:]
    return {"data": [d.dict() for d in data]}

# 数据分析接口
@app.get("/api/analytics/{robot_id}/battery")
async def analyze_battery(robot_id: str):
    """电池电量趋势分析"""
    if robot_id not in sensor_history:
        return {"error": "No data"}
    
    data = sensor_history[robot_id]
    if not data:
        return {"error": "No data"}
    
    battery_levels = [d.battery for d in data]
    
    return {
        "current": battery_levels[-1],
        "min": min(battery_levels),
        "max": max(battery_levels),
        "avg": sum(battery_levels) / len(battery_levels),
        "trend": "decreasing" if battery_levels[-1] < battery_levels[0] else "increasing"
    }

@app.get("/api/analytics/{robot_id}/performance")
async def analyze_performance(robot_id: str):
    """性能分析"""
    if robot_id not in command_logs:
        return {"error": "No data"}
    
    logs = command_logs[robot_id]
    if not logs:
        return {"error": "No data"}
    
    total_commands = len(logs)
    successful_commands = sum(1 for log in logs if log.success)
    avg_response_time = sum(log.response_time_ms for log in logs) / total_commands
    
    return {
        "total_commands": total_commands,
        "success_rate": successful_commands / total_commands,
        "avg_response_time_ms": avg_response_time,
        "commands_per_action": _count_by_command(logs)
    }

def _count_by_command(logs: List[CommandLog]) -> Dict[str, int]:
    counts = defaultdict(int)
    for log in logs:
        counts[log.command] += 1
    return dict(counts)

# WebSocket端点（实时数据推送）
@app.websocket("/ws/{robot_id}")
async def websocket_endpoint(websocket: WebSocket, robot_id: str):
    await manager.connect(robot_id, websocket)
    try:
        while True:
            data = await websocket.receive_text()
            # 处理接收到的消息
            await manager.send_personal_message(f"Echo: {data}", robot_id)
    except WebSocketDisconnect:
        manager.disconnect(robot_id)

# ===== LLM 代理服务端点 =====

@app.post("/api/llm/chat")
async def llm_chat(request: LLMChatRequest):
    """LLM 文本对话代理"""
    response = await llm_proxy.chat(request)
    return response.dict()

@app.post("/api/llm/vision")
async def llm_vision_chat(request: LLMVisionRequest):
    """LLM 视觉对话代理"""
    response = await llm_proxy.vision_chat(request)
    return response.dict()

@app.get("/api/llm/stats")
async def get_llm_stats():
    """获取 LLM 使用统计"""
    return llm_proxy.get_statistics()

@app.post("/api/llm/cache/clear")
async def clear_llm_cache():
    """清空 LLM 缓存"""
    llm_proxy.clear_cache()
    return {"status": "success", "message": "Cache cleared"}

# ===== ReAct 任务管理端点 =====

class TaskCreateRequest(BaseModel):
    robot_id: str
    description: str
    type: str = "CUSTOM"
    created_by: str = "mobile_app"
    metadata: Optional[Dict[str, Any]] = None

class TaskUpdateRequest(BaseModel):
    status: Optional[str] = None
    error_message: Optional[str] = None

@app.post("/api/tasks/create")
async def create_task_v2(request: TaskCreateRequest):
    """创建新任务（统一协议版）"""
    task_id = task_manager.create_task(
        robot_id=request.robot_id,
        description=request.description,
        task_type=request.type,
        created_by=request.created_by,
        metadata=request.metadata
    )
    
    # 广播任务创建事件
    event = RobotEvent(
        event_id=f"evt_{datetime.utcnow().strftime('%Y%m%dT%H%M%SZ')}_{task_id}",
        robot_id=request.robot_id,
        task_id=task_id,
        action_id=None,
        type="TASK_CREATED",
        timestamp=datetime.utcnow(),
        payload={
            "task_id": task_id,
            "type": request.type,
            "description": request.description
        }
    )
    await manager.broadcast(json.dumps({"type": "robot_event", "event": event.dict()}))
    
    return {"status": "success", "task_id": task_id}

@app.put("/api/tasks/{task_id}")
async def update_task(task_id: str, request: TaskUpdateRequest):
    """更新任务状态"""
    try:
        if request.status:
            task_manager.update_task_status(task_id, request.status, request.error_message)
        return {"status": "success"}
    except ValueError as e:
        raise HTTPException(status_code=404, detail=str(e))

@app.post("/api/tasks/{task_id}/assign")
async def assign_task(task_id: str, robot_id: str):
    """分配任务给机器人"""
    success = task_manager.assign_task_to_robot(task_id, robot_id)
    if not success:
        raise HTTPException(status_code=400, detail="Cannot assign task")
    return {"status": "success"}

@app.get("/api/tasks/{task_id}")
async def get_task(task_id: str):
    """获取任务详情"""
    task = task_manager.get_task(task_id)
    if not task:
        raise HTTPException(status_code=404, detail="Task not found")
    return task.dict()

@app.get("/api/tasks/{robot_id}/history")
async def get_task_history(robot_id: str, limit: int = 50):
    """获取任务历史"""
    tasks = task_manager.get_robot_tasks(robot_id, limit)
    return {"tasks": [t.dict() for t in tasks]}

@app.get("/api/tasks/stats")
async def get_task_stats(robot_id: Optional[str] = None):
    """获取任务统计"""
    return task_manager.get_task_statistics(robot_id)

@app.get("/api/tasks/{robot_id}/patterns")
async def analyze_task_patterns(robot_id: str):
    """分析任务模式"""
    return task_manager.analyze_task_patterns(robot_id)

@app.get("/api/tasks/failures/analysis")
async def get_failure_analysis(robot_id: Optional[str] = None):
    """失败分析"""
    return task_manager.get_failure_analysis(robot_id)

@app.post("/api/tasks/templates/create")
async def create_template(task_id: str, template_name: str):
    """从成功任务创建模板"""
    try:
        template_id = task_manager.create_template_from_task(task_id, template_name)
        return {"status": "success", "template_id": template_id}
    except ValueError as e:
        raise HTTPException(status_code=400, detail=str(e))

@app.get("/api/tasks/templates")
async def get_templates():
    """获取所有任务模板"""
    templates = task_manager.get_templates()
    return {"templates": [t.dict() for t in templates]}

# ===== 语音服务端点 =====

@app.websocket("/ws/asr/{session_id}")
async def websocket_asr(websocket: WebSocket, session_id: str):
    """流式语音识别 WebSocket"""
    await websocket.accept()
    
    # 创建 ASR 会话
    asr_config = ASRConfig(
        provider="aliyun",
        sample_rate=16000,
        language="zh-CN"
    )
    
    asr = await voice_manager.create_asr_session(session_id, asr_config)
    
    # 设置回调
    async def on_partial(result: ASRResult):
        await websocket.send_json({
            "type": "partial",
            "text": result.text,
            "confidence": result.confidence
        })
    
    async def on_final(result: ASRResult):
        await websocket.send_json({
            "type": "final",
            "text": result.text,
            "confidence": result.confidence
        })
    
    async def on_error(error: str):
        await websocket.send_json({
            "type": "error",
            "message": error
        })
    
    asr.set_callbacks(
        partial_callback=on_partial,
        final_callback=on_final,
        error_callback=on_error
    )
    
    try:
        await asr.start()
        
        while True:
            # 接收音频数据
            data = await websocket.receive_bytes()
            
            if data == b"END":
                # 结束信号
                await asr.stop()
                break
            
            # 发送音频数据到 ASR
            await asr.send_audio(data)
    
    except WebSocketDisconnect:
        pass
    finally:
        await voice_manager.close_asr_session(session_id)

@app.post("/api/tts/synthesize")
async def text_to_speech(text: str, voice: Optional[str] = None):
    """文本转语音"""
    try:
        result = await voice_manager.synthesize_speech(text)
        
        # 返回 Base64 编码的音频数据
        import base64
        audio_base64 = base64.b64encode(result.audio_data).decode('utf-8')
        
        return {
            "status": "success",
            "audio_data": audio_base64,
            "format": result.format,
            "sample_rate": result.sample_rate,
            "duration_ms": result.duration_ms
        }
    except Exception as e:
        raise HTTPException(status_code=500, detail=str(e))

@app.get("/api/voice/stats")
async def get_voice_stats():
    """获取语音服务统计"""
    return voice_manager.get_statistics()

# ===== MCP Tools 端点 =====

@app.post("/api/mcp/tools/register")
async def register_tool(tool: ToolDefinition):
    """注册MCP工具"""
    tool_id = mcp_registry.register_tool(tool)
    return {"status": "success", "tool_id": tool_id}

@app.delete("/api/mcp/tools/{tool_id}")
async def unregister_tool(tool_id: str):
    """注销MCP工具"""
    success = mcp_registry.unregister_tool(tool_id)
    if success:
        return {"status": "success"}
    else:
        raise HTTPException(status_code=404, detail="Tool not found")

@app.get("/api/mcp/tools")
async def list_tools(
    category: Optional[str] = None,
    cloud_only: Optional[bool] = None
):
    """列出MCP工具"""
    tools = mcp_registry.list_tools(category=category, cloud_only=cloud_only)
    return {"tools": [t.dict() for t in tools]}

@app.get("/api/mcp/tools/{tool_id}")
async def get_tool(tool_id: str):
    """获取工具定义"""
    tool = mcp_registry.get_tool(tool_id)
    if not tool:
        raise HTTPException(status_code=404, detail="Tool not found")
    return tool.dict()

@app.post("/api/mcp/tools/execute")
async def execute_tool(request: ToolExecutionRequest):
    """执行工具"""
    result = await mcp_registry.execute_tool(request)
    return result.dict()

@app.get("/api/mcp/stats")
async def get_mcp_stats():
    """获取MCP统计信息"""
    return mcp_registry.get_statistics()

# ===== RAG 知识库端点 =====

@app.post("/api/knowledge/documents")
async def add_document(document: Document):
    """添加文档到知识库"""
    result = await rag_service.add_document(document)
    return result

@app.delete("/api/knowledge/documents/{doc_id}")
async def delete_document(doc_id: str):
    """删除文档"""
    success = rag_service.delete_document(doc_id)
    if success:
        return {"status": "success", "doc_id": doc_id}
    else:
        raise HTTPException(status_code=404, detail="Document not found")

@app.get("/api/knowledge/documents/{doc_id}")
async def get_document(doc_id: str):
    """获取文档详情"""
    doc = rag_service.get_document(doc_id)
    if not doc:
        raise HTTPException(status_code=404, detail="Document not found")
    return doc.dict()

@app.get("/api/knowledge/documents")
async def list_documents(
    category: Optional[str] = None,
    tags: Optional[str] = None,
    limit: int = 50
):
    """列出文档"""
    tag_list = tags.split(",") if tags else None
    docs = rag_service.list_documents(category=category, tags=tag_list, limit=limit)
    return {"documents": [d.dict() for d in docs]}

@app.post("/api/knowledge/search")
async def search_knowledge(query: SearchQuery):
    """检索知识库"""
    results = await rag_service.search(query)
    return {"results": [r.dict() for r in results]}

@app.post("/api/knowledge/rag-context")
async def build_rag_context(query: str, top_k: int = 5):
    """构建RAG上下文（用于LLM增强）"""
    context = await rag_service.build_rag_context(query, top_k)
    return context.dict()

@app.post("/api/knowledge/llm-enhanced")
async def llm_with_rag(question: str, top_k: int = 3):
    """RAG增强的LLM对话"""
    # 检索相关知识
    rag_context = await rag_service.build_rag_context(question, top_k)
    
    # 构造增强Prompt
    system_prompt = f"""你是一个机器狗助手。请基于以下知识库内容回答用户问题。
    
知识库内容：
{rag_context.context_text}

如果知识库中没有相关信息，请明确告知用户。"""
    
    # 调用LLM
    from llm_proxy import LLMChatRequest, Message
    llm_request = LLMChatRequest(
        messages=[
            Message(role="system", content=system_prompt),
            Message(role="user", content=question)
        ],
        temperature=0.3,
        max_tokens=500
    )
    
    llm_response = await llm_proxy.chat(llm_request)
    
    return {
        "question": question,
        "answer": llm_response.content,
        "sources": [
            {"doc_id": r.doc_id, "score": r.score}
            for r in rag_context.retrieved_docs
        ],
        "context_used": rag_context.total_chunks > 0
    }

@app.get("/api/knowledge/stats")
async def get_knowledge_stats():
    """获取知识库统计信息"""
    return rag_service.get_statistics()

@app.post("/api/knowledge/initialize")
async def initialize_knowledge_base():
    """初始化知识库（添加默认文档）"""
    result = await rag_service.initialize_knowledge_base()
    return result

# ===== OTA 固件管理端点 =====

@app.post("/api/ota/firmware")
async def add_firmware(firmware: FirmwareVersion):
    """添加固件版本"""
    result = ota_service.add_firmware_version(firmware)
    return result

@app.get("/api/ota/firmware/{version_id}")
async def get_firmware(version_id: str):
    """获取固件版本信息"""
    firmware = ota_service.get_firmware_version(version_id)
    if not firmware:
        raise HTTPException(status_code=404, detail="Firmware not found")
    return firmware.dict()

@app.get("/api/ota/firmware")
async def list_firmware(
    channel: Optional[str] = None,
    active_only: bool = True,
    limit: int = 50
):
    """列出固件版本"""
    channel_enum = ReleaseChannel(channel) if channel else None
    versions = ota_service.list_firmware_versions(
        channel=channel_enum,
        active_only=active_only,
        limit=limit
    )
    return {"versions": [v.dict() for v in versions]}

@app.delete("/api/ota/firmware/{version_id}")
async def deactivate_firmware(version_id: str):
    """停用固件版本"""
    success = ota_service.deactivate_version(version_id)
    if success:
        return {"status": "success", "message": f"Version {version_id} deactivated"}
    else:
        raise HTTPException(status_code=404, detail="Firmware not found")

@app.get("/api/ota/check-update")
async def check_update(
    robot_id: str,
    current_version: str,
    channel: str = "stable"
):
    """检查更新"""
    channel_enum = ReleaseChannel(channel)
    result = ota_service.check_update(robot_id, current_version, channel_enum)
    return result

@app.post("/api/ota/upgrade")
async def create_upgrade_task(
    robot_id: str,
    from_version: str,
    to_version: str
):
    """创建升级任务"""
    result = ota_service.create_upgrade_task(robot_id, from_version, to_version)
    return result

@app.put("/api/ota/tasks/{task_id}")
async def update_upgrade_task(
    task_id: str,
    status: str,
    progress: Optional[int] = None,
    error_message: Optional[str] = None,
    log: Optional[str] = None
):
    """更新升级任务状态"""
    status_enum = UpgradeStatus(status)
    success = ota_service.update_task_status(
        task_id=task_id,
        status=status_enum,
        progress=progress,
        error_message=error_message,
        log=log
    )
    if success:
        return {"status": "success"}
    else:
        raise HTTPException(status_code=404, detail="Task not found")

@app.get("/api/ota/tasks/{task_id}")
async def get_upgrade_task(task_id: str):
    """获取升级任务详情"""
    task = ota_service.get_upgrade_task(task_id)
    if not task:
        raise HTTPException(status_code=404, detail="Task not found")
    return task.dict()

@app.get("/api/ota/robots/{robot_id}/history")
async def get_upgrade_history(robot_id: str, limit: int = 20):
    """获取机器人升级历史"""
    tasks = ota_service.get_robot_upgrade_history(robot_id, limit)
    return {"history": [t.dict() for t in tasks]}

@app.post("/api/ota/tasks/{task_id}/retry")
async def retry_upgrade_task(task_id: str):
    """重试失败的升级任务"""
    result = ota_service.retry_failed_task(task_id)
    return result

@app.post("/api/ota/policies")
async def create_policy(policy: UpgradePolicy):
    """创建升级策略"""
    policy_id = ota_service.create_upgrade_policy(policy)
    return {"status": "success", "policy_id": policy_id}

@app.get("/api/ota/stats")
async def get_ota_stats():
    """获取OTA统计信息"""
    return ota_service.get_statistics()

@app.get("/api/ota/firmware/{version_id}/stats")
async def get_version_stats(version_id: str):
    """获取版本统计"""
    stats = ota_service.get_version_statistics(version_id)
    if not stats:
        raise HTTPException(status_code=404, detail="Firmware not found")
    return stats

@app.get("/api/ota/analysis/failures")
async def get_failure_analysis():
    """获取失败分析"""
    return ota_service.get_failure_analysis()

# ===== 视频流处理端点 =====

@app.post("/api/video/streams")
async def create_video_stream(
    robot_id: str,
    format: str = "h264",
    quality: str = "medium"
):
    """创建视频流会话"""
    format_enum = VideoFormat(format)
    quality_enum = VideoQuality(quality)
    stream_id = video_service.create_stream(robot_id, format_enum, quality_enum)
    return {"status": "success", "stream_id": stream_id}

@app.post("/api/video/streams/{stream_id}/frames")
async def upload_video_frame(stream_id: str, frame_data: bytes):
    """上传视频帧"""
    result = await video_service.receive_frame(stream_id, frame_data)
    return result

@app.post("/api/video/streams/{stream_id}/record/start")
async def start_video_recording(
    stream_id: str,
    event_type: str = "manual_record"
):
    """开始录制"""
    event_type_enum = EventType(event_type)
    result = video_service.start_recording(stream_id, event_type_enum)
    return result

@app.post("/api/video/streams/{stream_id}/record/stop")
async def stop_video_recording(
    stream_id: str,
    duration_ms: int,
    file_size: int
):
    """停止录制"""
    result = video_service.stop_recording(stream_id, duration_ms, file_size)
    return result

@app.delete("/api/video/streams/{stream_id}")
async def close_video_stream(stream_id: str):
    """关闭视频流"""
    success = video_service.close_stream(stream_id)
    if success:
        return {"status": "success", "message": "Stream closed"}
    else:
        raise HTTPException(status_code=404, detail="Stream not found")

@app.get("/api/video/clips/{clip_id}")
async def get_video_clip(clip_id: str):
    """获取视频片段信息"""
    clip = video_service.get_clip(clip_id)
    if not clip:
        raise HTTPException(status_code=404, detail="Clip not found")
    return clip.dict()

@app.get("/api/video/clips")
async def list_video_clips(robot_id: Optional[str] = None, limit: int = 50):
    """列出视频片段"""
    clips = video_service.list_clips(robot_id=robot_id, limit=limit)
    return {"clips": [c.dict() for c in clips]}

@app.delete("/api/video/clips/{clip_id}")
async def delete_video_clip(clip_id: str):
    """删除视频片段"""
    success = video_service.delete_clip(clip_id)
    if success:
        return {"status": "success", "message": "Clip deleted"}
    else:
        raise HTTPException(status_code=404, detail="Clip not found")

@app.post("/api/video/events")
async def create_video_event(
    robot_id: str,
    event_type: str,
    clip_id: Optional[str] = None,
    confidence: float = 1.0,
    metadata: Optional[Dict[str, Any]] = None,
    tags: Optional[List[str]] = None
):
    """创建视频事件"""
    event_type_enum = EventType(event_type)
    event_id = video_service.create_event(
        robot_id=robot_id,
        event_type=event_type_enum,
        clip_id=clip_id,
        confidence=confidence,
        metadata=metadata,
        tags=tags
    )
    return {"status": "success", "event_id": event_id}

@app.get("/api/video/events/{event_id}")
async def get_video_event(event_id: str):
    """获取视频事件"""
    event = video_service.get_event(event_id)
    if not event:
        raise HTTPException(status_code=404, detail="Event not found")
    return event.dict()

@app.get("/api/video/events")
async def list_video_events(
    robot_id: Optional[str] = None,
    event_type: Optional[str] = None,
    limit: int = 50
):
    """列出视频事件"""
    event_type_enum = EventType(event_type) if event_type else None
    events = video_service.list_events(
        robot_id=robot_id,
        event_type=event_type_enum,
        limit=limit
    )
    return {"events": [e.dict() for e in events]}

@app.post("/api/video/search")
async def search_videos(query: VideoSearchQuery):
    """检索视频"""
    results = video_service.search_videos(query)
    return {"results": results}

@app.get("/api/video/stats")
async def get_video_stats():
    """获取视频统计信息"""
    return video_service.get_statistics()

@app.get("/api/video/robots/{robot_id}/stats")
async def get_robot_video_stats(robot_id: str):
    """获取机器人视频统计"""
    return video_service.get_robot_statistics(robot_id)

@app.post("/api/video/cleanup")
async def cleanup_old_videos(days: int = 30):
    """清理旧视频"""
    result = video_service.cleanup_old_videos(days)
    return result

# 健康检查
@app.get("/health")
async def health_check():
    return {
        "status": "healthy",
        "robots_count": len(robots),
        "active_connections": len(manager.active_connections),
        "llm_requests": llm_proxy.total_requests,
        "llm_cache_hit_rate": f"{(llm_proxy.cache_hits / max(llm_proxy.total_requests, 1)) * 100:.2f}%",
        "total_tasks": task_manager.total_tasks,
        "task_success_rate": f"{(task_manager.successful_tasks / max(task_manager.total_tasks, 1)) * 100:.2f}%",
        "voice_asr_sessions": len(voice_manager.asr_services),
        "voice_tts_requests": voice_manager.total_tts_requests,
        "mcp_total_tools": len(mcp_registry.tools),
        "mcp_executions": mcp_registry.total_executions,
        "knowledge_documents": rag_service.total_documents,
        "knowledge_chunks": rag_service.total_chunks,
        "knowledge_queries": rag_service.total_queries,
        "ota_firmware_versions": len(ota_service.firmware_versions),
        "ota_total_upgrades": ota_service.total_upgrades,
        "ota_success_rate": f"{(ota_service.successful_upgrades / max(ota_service.total_upgrades, 1)) * 100:.2f}%",
        "video_total_clips": video_service.total_clips,
        "video_total_events": video_service.total_events,
        "video_storage_mb": f"{video_service.total_storage_bytes / 1024 / 1024:.2f}",
        "video_active_streams": len(video_service.active_streams)
    }

@app.on_event("shutdown")
async def shutdown_event():
    """关闭时清理资源"""
    await llm_proxy.close()
    await voice_manager.close_all()

if __name__ == "__main__":
    import uvicorn
    uvicorn.run(app, host="0.0.0.0", port=8000)
