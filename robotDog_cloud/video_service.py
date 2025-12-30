"""
视频流处理与存储服务
支持视频上传、事件检测、存储管理和检索
"""

from typing import List, Dict, Any, Optional
from pydantic import BaseModel, Field
from datetime import datetime, timedelta
from enum import Enum
import hashlib
import os
import json
from collections import defaultdict
import asyncio


# ============ 数据模型 ============

class VideoFormat(str, Enum):
    """视频格式"""
    H264 = "h264"
    H265 = "h265"
    MJPEG = "mjpeg"
    VP8 = "vp8"
    VP9 = "vp9"


class VideoQuality(str, Enum):
    """视频质量"""
    LOW = "low"  # 240p
    MEDIUM = "medium"  # 480p
    HIGH = "high"  # 720p
    ULTRA = "ultra"  # 1080p


class EventType(str, Enum):
    """事件类型"""
    OBJECT_DETECTED = "object_detected"  # 物体检测
    PERSON_DETECTED = "person_detected"  # 人员检测
    MOTION_DETECTED = "motion_detected"  # 运动检测
    FALL_DETECTED = "fall_detected"  # 跌倒检测
    COLLISION = "collision"  # 碰撞
    LOW_BATTERY = "low_battery"  # 低电量
    ERROR = "error"  # 错误事件
    MANUAL_RECORD = "manual_record"  # 手动录制


class VideoClip(BaseModel):
    """视频片段"""
    clip_id: str
    robot_id: str
    
    file_path: str
    file_size: int  # 字节
    duration_ms: int  # 毫秒
    
    format: VideoFormat
    quality: VideoQuality
    resolution: str  # "640x480"
    fps: int
    
    start_time: datetime
    end_time: datetime
    
    thumbnail_path: Optional[str] = None
    
    created_at: datetime = Field(default_factory=datetime.now)


class VideoEvent(BaseModel):
    """视频事件"""
    event_id: str
    robot_id: str
    clip_id: Optional[str] = None
    
    event_type: EventType
    timestamp: datetime
    
    # 事件元数据
    confidence: float = 1.0  # 0-1
    metadata: Dict[str, Any] = {}  # 事件相关数据
    
    # 关联信息
    related_task_id: Optional[str] = None
    tags: List[str] = []
    
    created_at: datetime = Field(default_factory=datetime.now)


class VideoStream(BaseModel):
    """视频流会话"""
    stream_id: str
    robot_id: str
    
    format: VideoFormat
    quality: VideoQuality
    
    started_at: datetime = Field(default_factory=datetime.now)
    last_frame_at: Optional[datetime] = None
    
    is_recording: bool = False
    current_clip_id: Optional[str] = None
    
    frames_received: int = 0
    bytes_received: int = 0


class VideoSearchQuery(BaseModel):
    """视频检索查询"""
    robot_id: Optional[str] = None
    event_type: Optional[EventType] = None
    tags: Optional[List[str]] = None
    
    start_time: Optional[datetime] = None
    end_time: Optional[datetime] = None
    
    min_duration_ms: Optional[int] = None
    max_duration_ms: Optional[int] = None
    
    limit: int = 50


# ============ 视频服务 ============

class VideoService:
    """视频流处理与存储服务"""
    
    def __init__(self, storage_path: str = "./video_storage"):
        self.storage_path = storage_path
        os.makedirs(storage_path, exist_ok=True)
        os.makedirs(os.path.join(storage_path, "clips"), exist_ok=True)
        os.makedirs(os.path.join(storage_path, "thumbnails"), exist_ok=True)
        
        # 数据存储
        self.video_clips: Dict[str, VideoClip] = {}
        self.video_events: Dict[str, VideoEvent] = {}
        self.active_streams: Dict[str, VideoStream] = {}
        
        # 索引
        self.clips_by_robot: Dict[str, List[str]] = defaultdict(list)
        self.events_by_type: Dict[EventType, List[str]] = defaultdict(list)
        self.events_by_robot: Dict[str, List[str]] = defaultdict(list)
        
        # 统计
        self.total_clips = 0
        self.total_events = 0
        self.total_storage_bytes = 0
        
        # 配置
        self.max_clip_duration_ms = 300000  # 5分钟
        self.auto_cleanup_days = 30  # 自动清理30天前的视频
    
    # ============ 视频流管理 ============
    
    def create_stream(
        self,
        robot_id: str,
        format: VideoFormat = VideoFormat.H264,
        quality: VideoQuality = VideoQuality.MEDIUM
    ) -> str:
        """创建视频流会话"""
        stream_id = self._generate_stream_id(robot_id)
        
        stream = VideoStream(
            stream_id=stream_id,
            robot_id=robot_id,
            format=format,
            quality=quality
        )
        
        self.active_streams[stream_id] = stream
        return stream_id
    
    async def receive_frame(
        self,
        stream_id: str,
        frame_data: bytes
    ) -> Dict[str, Any]:
        """接收视频帧"""
        stream = self.active_streams.get(stream_id)
        if not stream:
            return {"status": "error", "message": "Stream not found"}
        
        # 更新统计
        stream.frames_received += 1
        stream.bytes_received += len(frame_data)
        stream.last_frame_at = datetime.now()
        
        # 如果正在录制，保存帧数据
        if stream.is_recording and stream.current_clip_id:
            # 实际实现中应写入视频文件
            # 这里仅模拟
            pass
        
        return {
            "status": "success",
            "frames_received": stream.frames_received
        }
    
    def start_recording(
        self,
        stream_id: str,
        event_type: EventType = EventType.MANUAL_RECORD
    ) -> Dict[str, Any]:
        """开始录制"""
        stream = self.active_streams.get(stream_id)
        if not stream:
            return {"status": "error", "message": "Stream not found"}
        
        if stream.is_recording:
            return {"status": "error", "message": "Already recording"}
        
        # 创建新的视频片段
        clip_id = self._generate_clip_id(stream.robot_id)
        clip_path = os.path.join(
            self.storage_path, "clips",
            f"{clip_id}.{stream.format.value}"
        )
        
        stream.is_recording = True
        stream.current_clip_id = clip_id
        
        # 创建事件
        event = VideoEvent(
            event_id=self._generate_event_id(),
            robot_id=stream.robot_id,
            clip_id=clip_id,
            event_type=event_type,
            timestamp=datetime.now()
        )
        self.video_events[event.event_id] = event
        self.events_by_type[event_type].append(event.event_id)
        self.events_by_robot[stream.robot_id].append(event.event_id)
        self.total_events += 1
        
        return {
            "status": "success",
            "clip_id": clip_id,
            "event_id": event.event_id,
            "message": "Recording started"
        }
    
    def stop_recording(
        self,
        stream_id: str,
        duration_ms: int,
        file_size: int
    ) -> Dict[str, Any]:
        """停止录制"""
        stream = self.active_streams.get(stream_id)
        if not stream:
            return {"status": "error", "message": "Stream not found"}
        
        if not stream.is_recording:
            return {"status": "error", "message": "Not recording"}
        
        clip_id = stream.current_clip_id
        if not clip_id:
            return {"status": "error", "message": "No active clip"}
        
        # 创建视频片段记录
        resolution = self._get_resolution_for_quality(stream.quality)
        clip = VideoClip(
            clip_id=clip_id,
            robot_id=stream.robot_id,
            file_path=os.path.join(
                self.storage_path, "clips",
                f"{clip_id}.{stream.format.value}"
            ),
            file_size=file_size,
            duration_ms=duration_ms,
            format=stream.format,
            quality=stream.quality,
            resolution=resolution,
            fps=30,
            start_time=datetime.now() - timedelta(milliseconds=duration_ms),
            end_time=datetime.now(),
            thumbnail_path=os.path.join(
                self.storage_path, "thumbnails",
                f"{clip_id}.jpg"
            )
        )
        
        self.video_clips[clip_id] = clip
        self.clips_by_robot[stream.robot_id].append(clip_id)
        self.total_clips += 1
        self.total_storage_bytes += file_size
        
        # 重置录制状态
        stream.is_recording = False
        stream.current_clip_id = None
        
        return {
            "status": "success",
            "clip_id": clip_id,
            "duration_ms": duration_ms,
            "file_size": file_size
        }
    
    def close_stream(self, stream_id: str) -> bool:
        """关闭视频流"""
        if stream_id in self.active_streams:
            # 如果正在录制，先停止
            stream = self.active_streams[stream_id]
            if stream.is_recording:
                # 估算时长
                if stream.last_frame_at:
                    duration = int((datetime.now() - stream.started_at).total_seconds() * 1000)
                    self.stop_recording(stream_id, duration, stream.bytes_received)
            
            del self.active_streams[stream_id]
            return True
        return False
    
    # ============ 视频片段管理 ============
    
    def get_clip(self, clip_id: str) -> Optional[VideoClip]:
        """获取视频片段"""
        return self.video_clips.get(clip_id)
    
    def list_clips(
        self,
        robot_id: Optional[str] = None,
        limit: int = 50
    ) -> List[VideoClip]:
        """列出视频片段"""
        if robot_id:
            clip_ids = self.clips_by_robot.get(robot_id, [])
            clips = [self.video_clips[cid] for cid in clip_ids if cid in self.video_clips]
        else:
            clips = list(self.video_clips.values())
        
        # 按时间降序排序
        clips.sort(key=lambda c: c.created_at, reverse=True)
        
        return clips[:limit]
    
    def delete_clip(self, clip_id: str) -> bool:
        """删除视频片段"""
        clip = self.video_clips.get(clip_id)
        if not clip:
            return False
        
        # 删除文件（实际实现）
        try:
            if os.path.exists(clip.file_path):
                os.remove(clip.file_path)
            if clip.thumbnail_path and os.path.exists(clip.thumbnail_path):
                os.remove(clip.thumbnail_path)
        except Exception as e:
            print(f"Error deleting files: {e}")
        
        # 更新统计
        self.total_storage_bytes -= clip.file_size
        self.total_clips -= 1
        
        # 删除索引
        if clip.robot_id in self.clips_by_robot:
            if clip_id in self.clips_by_robot[clip.robot_id]:
                self.clips_by_robot[clip.robot_id].remove(clip_id)
        
        # 删除记录
        del self.video_clips[clip_id]
        
        return True
    
    # ============ 事件管理 ============
    
    def create_event(
        self,
        robot_id: str,
        event_type: EventType,
        clip_id: Optional[str] = None,
        confidence: float = 1.0,
        metadata: Optional[Dict[str, Any]] = None,
        tags: Optional[List[str]] = None
    ) -> str:
        """创建视频事件"""
        event = VideoEvent(
            event_id=self._generate_event_id(),
            robot_id=robot_id,
            clip_id=clip_id,
            event_type=event_type,
            timestamp=datetime.now(),
            confidence=confidence,
            metadata=metadata or {},
            tags=tags or []
        )
        
        self.video_events[event.event_id] = event
        self.events_by_type[event_type].append(event.event_id)
        self.events_by_robot[robot_id].append(event.event_id)
        self.total_events += 1
        
        return event.event_id
    
    def get_event(self, event_id: str) -> Optional[VideoEvent]:
        """获取事件"""
        return self.video_events.get(event_id)
    
    def list_events(
        self,
        robot_id: Optional[str] = None,
        event_type: Optional[EventType] = None,
        limit: int = 50
    ) -> List[VideoEvent]:
        """列出事件"""
        if event_type:
            event_ids = self.events_by_type.get(event_type, [])
            events = [self.video_events[eid] for eid in event_ids if eid in self.video_events]
        elif robot_id:
            event_ids = self.events_by_robot.get(robot_id, [])
            events = [self.video_events[eid] for eid in event_ids if eid in self.video_events]
        else:
            events = list(self.video_events.values())
        
        # 按时间降序排序
        events.sort(key=lambda e: e.timestamp, reverse=True)
        
        return events[:limit]
    
    # ============ 检索功能 ============
    
    def search_videos(self, query: VideoSearchQuery) -> List[Dict[str, Any]]:
        """检索视频"""
        clips = list(self.video_clips.values())
        
        # 过滤条件
        if query.robot_id:
            clips = [c for c in clips if c.robot_id == query.robot_id]
        
        if query.start_time:
            clips = [c for c in clips if c.start_time >= query.start_time]
        
        if query.end_time:
            clips = [c for c in clips if c.end_time <= query.end_time]
        
        if query.min_duration_ms:
            clips = [c for c in clips if c.duration_ms >= query.min_duration_ms]
        
        if query.max_duration_ms:
            clips = [c for c in clips if c.duration_ms <= query.max_duration_ms]
        
        # 如果指定了事件类型或标签，关联事件
        if query.event_type or query.tags:
            clip_events = {}
            for clip in clips:
                # 查找关联的事件
                related_events = [
                    e for e in self.video_events.values()
                    if e.clip_id == clip.clip_id
                ]
                
                if query.event_type:
                    related_events = [
                        e for e in related_events
                        if e.event_type == query.event_type
                    ]
                
                if query.tags:
                    related_events = [
                        e for e in related_events
                        if any(tag in e.tags for tag in query.tags)
                    ]
                
                if related_events:
                    clip_events[clip.clip_id] = related_events
            
            # 只保留有匹配事件的片段
            clips = [c for c in clips if c.clip_id in clip_events]
        else:
            clip_events = {}
        
        # 排序
        clips.sort(key=lambda c: c.start_time, reverse=True)
        clips = clips[:query.limit]
        
        # 构造结果
        results = []
        for clip in clips:
            result = {
                "clip": clip.dict(),
                "events": [
                    e.dict() for e in clip_events.get(clip.clip_id, [])
                ]
            }
            results.append(result)
        
        return results
    
    # ============ 统计分析 ============
    
    def get_statistics(self) -> Dict[str, Any]:
        """获取统计信息"""
        return {
            "total_clips": self.total_clips,
            "total_events": self.total_events,
            "total_storage_mb": self.total_storage_bytes / 1024 / 1024,
            "active_streams": len(self.active_streams),
            "recording_streams": len([
                s for s in self.active_streams.values()
                if s.is_recording
            ]),
            "events_by_type": {
                event_type.value: len(event_ids)
                for event_type, event_ids in self.events_by_type.items()
            },
            "clips_by_robot": {
                robot_id: len(clip_ids)
                for robot_id, clip_ids in self.clips_by_robot.items()
            }
        }
    
    def get_robot_statistics(self, robot_id: str) -> Dict[str, Any]:
        """获取机器人视频统计"""
        clips = self.list_clips(robot_id=robot_id, limit=999999)
        events = self.list_events(robot_id=robot_id, limit=999999)
        
        total_duration_ms = sum(c.duration_ms for c in clips)
        total_size = sum(c.file_size for c in clips)
        
        event_counts = defaultdict(int)
        for event in events:
            event_counts[event.event_type.value] += 1
        
        return {
            "robot_id": robot_id,
            "total_clips": len(clips),
            "total_events": len(events),
            "total_duration_seconds": total_duration_ms / 1000,
            "total_storage_mb": total_size / 1024 / 1024,
            "event_distribution": dict(event_counts),
            "avg_clip_duration_seconds": (total_duration_ms / len(clips) / 1000) if clips else 0
        }
    
    # ============ 清理功能 ============
    
    def cleanup_old_videos(self, days: int = 30) -> Dict[str, Any]:
        """清理旧视频"""
        cutoff_time = datetime.now() - timedelta(days=days)
        
        deleted_clips = []
        deleted_size = 0
        
        for clip_id, clip in list(self.video_clips.items()):
            if clip.created_at < cutoff_time:
                deleted_size += clip.file_size
                self.delete_clip(clip_id)
                deleted_clips.append(clip_id)
        
        return {
            "deleted_count": len(deleted_clips),
            "freed_space_mb": deleted_size / 1024 / 1024,
            "message": f"Deleted {len(deleted_clips)} clips older than {days} days"
        }
    
    # ============ 工具方法 ============
    
    def _generate_stream_id(self, robot_id: str) -> str:
        """生成流ID"""
        timestamp = datetime.now().strftime("%Y%m%d%H%M%S")
        return f"stream_{robot_id}_{timestamp}"
    
    def _generate_clip_id(self, robot_id: str) -> str:
        """生成片段ID"""
        timestamp = datetime.now().strftime("%Y%m%d%H%M%S%f")
        return f"clip_{robot_id}_{timestamp}"
    
    def _generate_event_id(self) -> str:
        """生成事件ID"""
        timestamp = datetime.now().strftime("%Y%m%d%H%M%S%f")
        random_part = hashlib.md5(str(timestamp).encode()).hexdigest()[:8]
        return f"event_{timestamp}_{random_part}"
    
    def _get_resolution_for_quality(self, quality: VideoQuality) -> str:
        """获取质量对应的分辨率"""
        resolution_map = {
            VideoQuality.LOW: "320x240",
            VideoQuality.MEDIUM: "640x480",
            VideoQuality.HIGH: "1280x720",
            VideoQuality.ULTRA: "1920x1080"
        }
        return resolution_map.get(quality, "640x480")
