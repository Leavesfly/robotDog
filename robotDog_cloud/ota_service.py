"""
OTA (Over-The-Air) 固件管理服务
支持固件版本管理、升级推送、回滚和统计
"""

from typing import List, Dict, Any, Optional
from pydantic import BaseModel, Field
from datetime import datetime
from enum import Enum
import hashlib
import os
import asyncio
from collections import defaultdict


# ============ 数据模型 ============

class FirmwareType(str, Enum):
    """固件类型"""
    FULL = "full"  # 完整固件
    INCREMENTAL = "incremental"  # 增量固件
    BOOTLOADER = "bootloader"  # 引导程序
    PARTITION = "partition"  # 分区固件


class ReleaseChannel(str, Enum):
    """发布渠道"""
    STABLE = "stable"  # 稳定版
    BETA = "beta"  # 测试版
    DEV = "dev"  # 开发版
    EMERGENCY = "emergency"  # 紧急修复版


class UpgradeStatus(str, Enum):
    """升级状态"""
    PENDING = "pending"  # 等待升级
    DOWNLOADING = "downloading"  # 下载中
    VERIFYING = "verifying"  # 校验中
    INSTALLING = "installing"  # 安装中
    SUCCESS = "success"  # 升级成功
    FAILED = "failed"  # 升级失败
    ROLLBACK = "rollback"  # 已回滚


class FirmwareVersion(BaseModel):
    """固件版本"""
    version_id: str
    version_name: str
    build_number: int
    firmware_type: FirmwareType
    channel: ReleaseChannel
    
    file_url: str
    file_size: int  # 字节
    checksum_md5: str
    checksum_sha256: str
    
    min_compatible_version: Optional[str] = None
    target_hardware: str = "ESP32-S3"
    
    release_notes: str = ""
    created_at: datetime = Field(default_factory=datetime.now)
    is_active: bool = True
    is_mandatory: bool = False  # 强制升级
    
    # 统计信息
    download_count: int = 0
    success_count: int = 0
    failed_count: int = 0


class UpgradeTask(BaseModel):
    """升级任务"""
    task_id: str
    robot_id: str
    
    from_version: str
    to_version: str
    firmware_id: str
    
    status: UpgradeStatus
    progress: int = 0  # 0-100
    
    started_at: datetime = Field(default_factory=datetime.now)
    completed_at: Optional[datetime] = None
    
    error_message: Optional[str] = None
    retry_count: int = 0
    max_retries: int = 3
    
    # 日志
    logs: List[str] = []


class RobotFirmwareInfo(BaseModel):
    """机器人固件信息"""
    robot_id: str
    current_version: str
    hardware_version: str
    last_upgrade_time: Optional[datetime] = None
    channel: ReleaseChannel = ReleaseChannel.STABLE


class UpgradePolicy(BaseModel):
    """升级策略"""
    policy_id: str
    name: str
    
    target_robots: List[str] = []  # 空列表表示全部机器人
    target_channel: ReleaseChannel
    
    auto_upgrade: bool = False
    upgrade_time_window: Optional[Dict[str, str]] = None  # {"start": "02:00", "end": "05:00"}
    
    allow_downgrade: bool = False
    force_upgrade_below_version: Optional[str] = None
    
    created_at: datetime = Field(default_factory=datetime.now)
    is_active: bool = True


# ============ OTA 服务 ============

class OTAService:
    """OTA 固件管理服务"""
    
    def __init__(self, storage_path: str = "./firmware_storage"):
        self.storage_path = storage_path
        os.makedirs(storage_path, exist_ok=True)
        
        # 数据存储
        self.firmware_versions: Dict[str, FirmwareVersion] = {}
        self.upgrade_tasks: Dict[str, UpgradeTask] = {}
        self.robot_firmware: Dict[str, RobotFirmwareInfo] = {}
        self.upgrade_policies: Dict[str, UpgradePolicy] = {}
        
        # 索引
        self.versions_by_channel: Dict[ReleaseChannel, List[str]] = defaultdict(list)
        self.tasks_by_robot: Dict[str, List[str]] = defaultdict(list)
        
        # 统计
        self.total_upgrades = 0
        self.successful_upgrades = 0
        self.failed_upgrades = 0
    
    # ============ 固件版本管理 ============
    
    def add_firmware_version(self, firmware: FirmwareVersion) -> Dict[str, Any]:
        """添加固件版本"""
        # 检查版本号是否已存在
        if firmware.version_id in self.firmware_versions:
            return {
                "status": "error",
                "message": f"Version {firmware.version_id} already exists"
            }
        
        # 保存固件信息
        self.firmware_versions[firmware.version_id] = firmware
        self.versions_by_channel[firmware.channel].append(firmware.version_id)
        
        return {
            "status": "success",
            "version_id": firmware.version_id,
            "message": f"Firmware version {firmware.version_name} added"
        }
    
    def get_firmware_version(self, version_id: str) -> Optional[FirmwareVersion]:
        """获取固件版本"""
        return self.firmware_versions.get(version_id)
    
    def list_firmware_versions(
        self,
        channel: Optional[ReleaseChannel] = None,
        active_only: bool = True,
        limit: int = 50
    ) -> List[FirmwareVersion]:
        """列出固件版本"""
        versions = list(self.firmware_versions.values())
        
        # 过滤
        if channel:
            versions = [v for v in versions if v.channel == channel]
        if active_only:
            versions = [v for v in versions if v.is_active]
        
        # 排序（按构建号降序）
        versions.sort(key=lambda v: v.build_number, reverse=True)
        
        return versions[:limit]
    
    def get_latest_version(
        self,
        channel: ReleaseChannel,
        hardware: str = "ESP32-S3"
    ) -> Optional[FirmwareVersion]:
        """获取最新版本"""
        versions = [
            v for v in self.firmware_versions.values()
            if v.channel == channel 
            and v.is_active 
            and v.target_hardware == hardware
        ]
        
        if not versions:
            return None
        
        # 返回构建号最高的版本
        return max(versions, key=lambda v: v.build_number)
    
    def deactivate_version(self, version_id: str) -> bool:
        """停用版本"""
        if version_id in self.firmware_versions:
            self.firmware_versions[version_id].is_active = False
            return True
        return False
    
    # ============ 升级检查 ============
    
    def check_update(
        self,
        robot_id: str,
        current_version: str,
        channel: ReleaseChannel
    ) -> Dict[str, Any]:
        """检查更新"""
        # 获取最新版本
        latest = self.get_latest_version(channel)
        
        if not latest:
            return {
                "has_update": False,
                "message": "No firmware available for this channel"
            }
        
        # 比较版本号（简化版：比较构建号）
        current_firmware = self.firmware_versions.get(current_version)
        if not current_firmware:
            # 无法识别当前版本，建议升级
            return {
                "has_update": True,
                "latest_version": latest.dict(),
                "is_mandatory": latest.is_mandatory,
                "message": "New version available"
            }
        
        if latest.build_number > current_firmware.build_number:
            # 检查兼容性
            if latest.min_compatible_version:
                min_version = self.firmware_versions.get(latest.min_compatible_version)
                if min_version and current_firmware.build_number < min_version.build_number:
                    return {
                        "has_update": False,
                        "message": f"Cannot upgrade: minimum compatible version is {latest.min_compatible_version}"
                    }
            
            return {
                "has_update": True,
                "latest_version": latest.dict(),
                "is_mandatory": latest.is_mandatory,
                "message": f"New version {latest.version_name} available"
            }
        
        return {
            "has_update": False,
            "message": "Already running the latest version"
        }
    
    # ============ 升级任务管理 ============
    
    def create_upgrade_task(
        self,
        robot_id: str,
        from_version: str,
        to_version: str
    ) -> Dict[str, Any]:
        """创建升级任务"""
        firmware = self.firmware_versions.get(to_version)
        if not firmware:
            return {
                "status": "error",
                "message": f"Firmware version {to_version} not found"
            }
        
        if not firmware.is_active:
            return {
                "status": "error",
                "message": f"Firmware version {to_version} is not active"
            }
        
        # 生成任务ID
        task_id = self._generate_task_id(robot_id, to_version)
        
        # 创建任务
        task = UpgradeTask(
            task_id=task_id,
            robot_id=robot_id,
            from_version=from_version,
            to_version=to_version,
            firmware_id=to_version,
            status=UpgradeStatus.PENDING
        )
        
        self.upgrade_tasks[task_id] = task
        self.tasks_by_robot[robot_id].append(task_id)
        self.total_upgrades += 1
        
        return {
            "status": "success",
            "task_id": task_id,
            "download_url": firmware.file_url,
            "checksum_md5": firmware.checksum_md5,
            "file_size": firmware.file_size
        }
    
    def update_task_status(
        self,
        task_id: str,
        status: UpgradeStatus,
        progress: Optional[int] = None,
        error_message: Optional[str] = None,
        log: Optional[str] = None
    ) -> bool:
        """更新任务状态"""
        task = self.upgrade_tasks.get(task_id)
        if not task:
            return False
        
        task.status = status
        
        if progress is not None:
            task.progress = progress
        
        if error_message:
            task.error_message = error_message
        
        if log:
            task.logs.append(f"[{datetime.now().strftime('%H:%M:%S')}] {log}")
        
        # 任务完成
        if status in [UpgradeStatus.SUCCESS, UpgradeStatus.FAILED, UpgradeStatus.ROLLBACK]:
            task.completed_at = datetime.now()
            
            if status == UpgradeStatus.SUCCESS:
                self.successful_upgrades += 1
                
                # 更新固件统计
                firmware = self.firmware_versions.get(task.to_version)
                if firmware:
                    firmware.success_count += 1
                
                # 更新机器人固件信息
                self.robot_firmware[task.robot_id] = RobotFirmwareInfo(
                    robot_id=task.robot_id,
                    current_version=task.to_version,
                    hardware_version="ESP32-S3",
                    last_upgrade_time=datetime.now()
                )
            
            elif status == UpgradeStatus.FAILED:
                self.failed_upgrades += 1
                task.retry_count += 1
                
                # 更新固件统计
                firmware = self.firmware_versions.get(task.to_version)
                if firmware:
                    firmware.failed_count += 1
        
        return True
    
    def get_upgrade_task(self, task_id: str) -> Optional[UpgradeTask]:
        """获取升级任务"""
        return self.upgrade_tasks.get(task_id)
    
    def get_robot_upgrade_history(
        self,
        robot_id: str,
        limit: int = 20
    ) -> List[UpgradeTask]:
        """获取机器人升级历史"""
        task_ids = self.tasks_by_robot.get(robot_id, [])
        tasks = [self.upgrade_tasks[tid] for tid in task_ids if tid in self.upgrade_tasks]
        
        # 排序（最新的在前）
        tasks.sort(key=lambda t: t.started_at, reverse=True)
        
        return tasks[:limit]
    
    def retry_failed_task(self, task_id: str) -> Dict[str, Any]:
        """重试失败的任务"""
        task = self.upgrade_tasks.get(task_id)
        if not task:
            return {"status": "error", "message": "Task not found"}
        
        if task.status != UpgradeStatus.FAILED:
            return {"status": "error", "message": "Task is not in failed state"}
        
        if task.retry_count >= task.max_retries:
            return {"status": "error", "message": "Max retries exceeded"}
        
        # 重置任务状态
        task.status = UpgradeStatus.PENDING
        task.progress = 0
        task.error_message = None
        task.logs.append(f"[{datetime.now().strftime('%H:%M:%S')}] Retrying (attempt {task.retry_count + 1})")
        
        return {"status": "success", "task_id": task_id}
    
    # ============ 升级策略 ============
    
    def create_upgrade_policy(self, policy: UpgradePolicy) -> str:
        """创建升级策略"""
        self.upgrade_policies[policy.policy_id] = policy
        return policy.policy_id
    
    def get_applicable_policies(
        self,
        robot_id: str,
        channel: ReleaseChannel
    ) -> List[UpgradePolicy]:
        """获取适用的升级策略"""
        policies = []
        
        for policy in self.upgrade_policies.values():
            if not policy.is_active:
                continue
            
            if policy.target_channel != channel:
                continue
            
            # 检查目标机器人
            if policy.target_robots and robot_id not in policy.target_robots:
                continue
            
            policies.append(policy)
        
        return policies
    
    # ============ 统计分析 ============
    
    def get_statistics(self) -> Dict[str, Any]:
        """获取统计信息"""
        return {
            "total_firmware_versions": len(self.firmware_versions),
            "active_versions": len([v for v in self.firmware_versions.values() if v.is_active]),
            "versions_by_channel": {
                channel.value: len(versions)
                for channel, versions in self.versions_by_channel.items()
            },
            "total_upgrades": self.total_upgrades,
            "successful_upgrades": self.successful_upgrades,
            "failed_upgrades": self.failed_upgrades,
            "success_rate": f"{(self.successful_upgrades / max(self.total_upgrades, 1)) * 100:.2f}%",
            "active_upgrade_tasks": len([
                t for t in self.upgrade_tasks.values()
                if t.status in [UpgradeStatus.PENDING, UpgradeStatus.DOWNLOADING, UpgradeStatus.INSTALLING]
            ]),
            "total_robots": len(self.robot_firmware)
        }
    
    def get_version_statistics(self, version_id: str) -> Optional[Dict[str, Any]]:
        """获取版本统计"""
        firmware = self.firmware_versions.get(version_id)
        if not firmware:
            return None
        
        # 统计使用该版本的机器人数量
        robots_count = len([
            r for r in self.robot_firmware.values()
            if r.current_version == version_id
        ])
        
        return {
            "version_id": version_id,
            "version_name": firmware.version_name,
            "download_count": firmware.download_count,
            "success_count": firmware.success_count,
            "failed_count": firmware.failed_count,
            "success_rate": f"{(firmware.success_count / max(firmware.success_count + firmware.failed_count, 1)) * 100:.2f}%",
            "current_users": robots_count,
            "is_active": firmware.is_active
        }
    
    def get_failure_analysis(self) -> Dict[str, Any]:
        """失败分析"""
        failed_tasks = [
            t for t in self.upgrade_tasks.values()
            if t.status == UpgradeStatus.FAILED
        ]
        
        # 按错误类型统计
        error_types = defaultdict(int)
        for task in failed_tasks:
            error_key = task.error_message or "Unknown"
            error_types[error_key] += 1
        
        # 按版本统计失败率
        version_failures = defaultdict(lambda: {"total": 0, "failed": 0})
        for task in self.upgrade_tasks.values():
            version_failures[task.to_version]["total"] += 1
            if task.status == UpgradeStatus.FAILED:
                version_failures[task.to_version]["failed"] += 1
        
        return {
            "total_failed": len(failed_tasks),
            "error_types": dict(error_types),
            "failure_by_version": {
                ver: {
                    "failed": stats["failed"],
                    "total": stats["total"],
                    "rate": f"{(stats['failed'] / stats['total']) * 100:.2f}%"
                }
                for ver, stats in version_failures.items()
            }
        }
    
    # ============ 工具方法 ============
    
    def _generate_task_id(self, robot_id: str, version: str) -> str:
        """生成任务ID"""
        timestamp = datetime.now().strftime("%Y%m%d%H%M%S")
        return f"ota_{robot_id}_{version}_{timestamp}"
    
    def calculate_file_checksum(self, file_path: str) -> Dict[str, str]:
        """计算文件校验和"""
        md5_hash = hashlib.md5()
        sha256_hash = hashlib.sha256()
        
        with open(file_path, "rb") as f:
            for chunk in iter(lambda: f.read(4096), b""):
                md5_hash.update(chunk)
                sha256_hash.update(chunk)
        
        return {
            "md5": md5_hash.hexdigest(),
            "sha256": sha256_hash.hexdigest()
        }
