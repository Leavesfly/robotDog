"""
ReAct 任务管理服务
记录完整的 Observe-Think-Act 执行历史并提供分析能力
"""

from pydantic import BaseModel
from typing import Optional, List, Dict, Any
from datetime import datetime
from collections import defaultdict
import json

# ===== 数据模型 =====

class Observation(BaseModel):
    """观察数据"""
    battery: float
    pitch: float
    roll: float
    yaw: float
    temperature: Optional[float] = None
    detected_objects: Optional[List[str]] = None
    location: Optional[Dict[str, float]] = None
    timestamp: datetime

class Thought(BaseModel):
    """思考过程"""
    reasoning: str  # 推理过程
    plan: str  # 行动计划
    confidence: Optional[float] = None  # 置信度
    timestamp: datetime

class Action(BaseModel):
    """执行动作"""
    action_id: Optional[str] = None  # 动作ID（格式：task_id_step_N）
    action_type: str  # 动作类型（对应 name）
    params: Optional[Dict[str, Any]] = None  # 动作参数
    status: str = "PENDING"  # 状态：PENDING / RUNNING / SUCCESS / FAILED
    result: Optional[str] = None  # 执行结果
    error_code: Optional[str] = None  # 错误代码
    error_message: Optional[str] = None  # 错误信息
    started_at: Optional[datetime] = None  # 开始时间
    finished_at: Optional[datetime] = None  # 结束时间
    execution_time_ms: float = 0.0  # 执行时长
    timestamp: datetime  # 记录时间
    
    # 向下兼容旧字段
    @property
    def success(self) -> bool:
        return self.status == "SUCCESS"

class ReActStep(BaseModel):
    """ReAct 单步记录"""
    step_number: int
    observation: Observation
    thought: Thought
    action: Action
    timestamp: datetime

class TaskExecution(BaseModel):
    """任务执行记录"""
    task_id: str
    robot_id: str
    type: str = "CUSTOM"  # 任务类型：NAVIGATE / PATROL / INSPECT / FETCH_OBJECT / CUSTOM
    description: str = ""  # 任务描述（兼容旧字段 task_description）
    status: str = "PENDING"  # 状态：PENDING / RUNNING / COMPLETED / FAILED / CANCELLED
    created_by: str = "unknown"  # 创建来源：mobile_app / voice / cloud_console / local_rule
    created_at: datetime  # 创建时间（兼容旧字段 start_time）
    updated_at: Optional[datetime] = None  # 更新时间
    metadata: Optional[Dict[str, Any]] = None  # 元数据（priority, source_session_id等）
    
    steps: List[ReActStep] = []  # 执行步骤
    end_time: Optional[datetime] = None
    total_time_ms: Optional[float] = None
    success: bool = False
    error_message: Optional[str] = None
    
    # LLM元数据
    llm_model: Optional[str] = None
    total_llm_calls: int = 0
    total_tokens: int = 0
    
    # 向下兼容旧字段
    @property
    def task_description(self) -> str:
        return self.description
    
    @property
    def start_time(self) -> datetime:
        return self.created_at

class TaskTemplate(BaseModel):
    """任务模板"""
    template_id: str
    name: str
    description: str
    typical_steps: int
    success_rate: float
    avg_execution_time_ms: float
    created_at: datetime

# ===== ReAct 任务管理器 =====

class ReActTaskManager:
    """ReAct 任务管理器"""
    
    def __init__(self):
        # 任务存储
        self.tasks: Dict[str, TaskExecution] = {}  # task_id -> TaskExecution
        self.tasks_by_robot: Dict[str, List[str]] = defaultdict(list)  # robot_id -> [task_ids]
        
        # 任务模板
        self.templates: Dict[str, TaskTemplate] = {}
        
        # 统计信息
        self.total_tasks = 0
        self.successful_tasks = 0
        self.failed_tasks = 0
    
    def create_task(
        self, 
        robot_id: str, 
        description: str, 
        task_id: Optional[str] = None,
        task_type: str = "CUSTOM",
        created_by: str = "unknown",
        metadata: Optional[Dict[str, Any]] = None
    ) -> str:
        """创建新任务"""
        if not task_id:
            # 生成 ISO8601 格式的 task_id
            timestamp = datetime.utcnow().strftime('%Y%m%dT%H%M%SZ')
            task_id = f"{robot_id}_{timestamp}"
        
        now = datetime.utcnow()
        task = TaskExecution(
            task_id=task_id,
            robot_id=robot_id,
            type=task_type,
            description=description,
            status="RUNNING",
            created_by=created_by,
            created_at=now,
            updated_at=now,
            metadata=metadata or {},
            steps=[]
        )
        
        self.tasks[task_id] = task
        self.tasks_by_robot[robot_id].append(task_id)
        self.total_tasks += 1
        
        return task_id
    
    def add_step(self, task_id: str, step: ReActStep):
        """添加执行步骤"""
        if task_id not in self.tasks:
            raise ValueError(f"Task {task_id} not found")
        
        self.tasks[task_id].steps.append(step)
        self.tasks[task_id].updated_at = datetime.utcnow()
    
    def update_task_status(self, task_id: str, status: str, error_message: Optional[str] = None):
        """更新任务状态"""
        if task_id not in self.tasks:
            raise ValueError(f"Task {task_id} not found")
        
        task = self.tasks[task_id]
        task.status = status
        task.updated_at = datetime.utcnow()
        if error_message:
            task.error_message = error_message
    
    def assign_task_to_robot(self, task_id: str, robot_id: str) -> bool:
        """分配任务给机器人"""
        if task_id not in self.tasks:
            return False
        
        task = self.tasks[task_id]
        if task.status != "PENDING":
            return False  # 只有 PENDING 状态才能分配
        
        task.robot_id = robot_id
        task.status = "RUNNING"
        task.updated_at = datetime.utcnow()
        
        # 添加到机器人任务列表
        if task_id not in self.tasks_by_robot[robot_id]:
            self.tasks_by_robot[robot_id].append(task_id)
        
        return True
    
    def complete_task(self, task_id: str, success: bool, error_message: Optional[str] = None):
        """完成任务"""
        if task_id not in self.tasks:
            raise ValueError(f"Task {task_id} not found")
        
        task = self.tasks[task_id]
        task.end_time = datetime.utcnow()
        task.updated_at = task.end_time
        task.total_time_ms = (task.end_time - task.created_at).total_seconds() * 1000
        task.success = success
        task.status = "COMPLETED" if success else "FAILED"
        task.error_message = error_message
        
        # 更新统计
        if success:
            self.successful_tasks += 1
        else:
            self.failed_tasks += 1
    
    def get_task(self, task_id: str) -> Optional[TaskExecution]:
        """获取任务"""
        return self.tasks.get(task_id)
    
    def get_robot_tasks(self, robot_id: str, limit: int = 50) -> List[TaskExecution]:
        """获取机器人的任务列表"""
        task_ids = self.tasks_by_robot.get(robot_id, [])
        tasks = [self.tasks[tid] for tid in task_ids[-limit:] if tid in self.tasks]
        return tasks
    
    def get_task_statistics(self, robot_id: Optional[str] = None) -> Dict[str, Any]:
        """获取任务统计"""
        if robot_id:
            task_ids = self.tasks_by_robot.get(robot_id, [])
            tasks = [self.tasks[tid] for tid in task_ids if tid in self.tasks]
        else:
            tasks = list(self.tasks.values())
        
        if not tasks:
            return {"error": "No tasks found"}
        
        total = len(tasks)
        successful = sum(1 for t in tasks if t.success)
        failed = sum(1 for t in tasks if not t.success and t.status != "running")
        running = sum(1 for t in tasks if t.status == "running")
        
        # 计算平均步数和执行时间
        completed_tasks = [t for t in tasks if t.total_time_ms is not None]
        avg_steps = sum(len(t.steps) for t in completed_tasks) / max(len(completed_tasks), 1)
        avg_time = sum(t.total_time_ms for t in completed_tasks) / max(len(completed_tasks), 1)
        
        # 成功率
        success_rate = (successful / max(total - running, 1)) * 100 if total > running else 0
        
        return {
            "total_tasks": total,
            "successful": successful,
            "failed": failed,
            "running": running,
            "success_rate": f"{success_rate:.2f}%",
            "avg_steps": round(avg_steps, 2),
            "avg_execution_time_ms": round(avg_time, 2)
        }
    
    def analyze_task_patterns(self, robot_id: str) -> Dict[str, Any]:
        """分析任务模式"""
        tasks = self.get_robot_tasks(robot_id, limit=100)
        
        if not tasks:
            return {"error": "No tasks found"}
        
        # 按任务描述分组
        task_groups = defaultdict(list)
        for task in tasks:
            # 简单的任务分类（可以改进为更智能的聚类）
            key = task.task_description[:50]  # 使用前50个字符作为分类
            task_groups[key].append(task)
        
        # 分析每个任务类型
        patterns = []
        for desc, group_tasks in task_groups.items():
            completed = [t for t in group_tasks if t.total_time_ms is not None]
            if not completed:
                continue
            
            success_count = sum(1 for t in completed if t.success)
            
            patterns.append({
                "task_type": desc,
                "count": len(group_tasks),
                "success_rate": f"{(success_count / len(completed)) * 100:.2f}%",
                "avg_steps": round(sum(len(t.steps) for t in completed) / len(completed), 2),
                "avg_time_ms": round(sum(t.total_time_ms for t in completed) / len(completed), 2)
            })
        
        # 按出现次数排序
        patterns.sort(key=lambda x: x["count"], reverse=True)
        
        return {
            "robot_id": robot_id,
            "total_unique_tasks": len(patterns),
            "patterns": patterns[:10]  # 返回前10个最常见的任务
        }
    
    def get_failure_analysis(self, robot_id: Optional[str] = None) -> Dict[str, Any]:
        """失败分析"""
        if robot_id:
            task_ids = self.tasks_by_robot.get(robot_id, [])
            tasks = [self.tasks[tid] for tid in task_ids if tid in self.tasks]
        else:
            tasks = list(self.tasks.values())
        
        failed_tasks = [t for t in tasks if not t.success and t.status == "failed"]
        
        if not failed_tasks:
            return {"total_failures": 0}
        
        # 分析失败原因
        error_categories = defaultdict(int)
        for task in failed_tasks:
            if task.error_message:
                # 简单的错误分类
                if "battery" in task.error_message.lower():
                    error_categories["low_battery"] += 1
                elif "timeout" in task.error_message.lower():
                    error_categories["timeout"] += 1
                elif "collision" in task.error_message.lower():
                    error_categories["collision"] += 1
                elif "imu" in task.error_message.lower() or "unstable" in task.error_message.lower():
                    error_categories["instability"] += 1
                else:
                    error_categories["other"] += 1
        
        return {
            "total_failures": len(failed_tasks),
            "failure_rate": f"{(len(failed_tasks) / max(len(tasks), 1)) * 100:.2f}%",
            "error_categories": dict(error_categories),
            "recent_failures": [
                {
                    "task_id": t.task_id,
                    "description": t.task_description,
                    "error": t.error_message,
                    "time": t.end_time.isoformat() if t.end_time else None
                }
                for t in failed_tasks[-5:]  # 最近5个失败
            ]
        }
    
    def create_template_from_task(self, task_id: str, template_name: str) -> str:
        """从成功任务创建模板"""
        if task_id not in self.tasks:
            raise ValueError(f"Task {task_id} not found")
        
        task = self.tasks[task_id]
        if not task.success:
            raise ValueError("Cannot create template from failed task")
        
        template_id = f"template_{datetime.now().strftime('%Y%m%d_%H%M%S')}"
        
        template = TaskTemplate(
            template_id=template_id,
            name=template_name,
            description=task.task_description,
            typical_steps=len(task.steps),
            success_rate=100.0,  # 初始为100%
            avg_execution_time_ms=task.total_time_ms or 0,
            created_at=datetime.now()
        )
        
        self.templates[template_id] = template
        return template_id
    
    def get_templates(self) -> List[TaskTemplate]:
        """获取所有模板"""
        return list(self.templates.values())
