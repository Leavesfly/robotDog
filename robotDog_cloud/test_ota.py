"""
OTA 固件管理服务测试脚本
"""

from ota_service import (
    OTAService, FirmwareVersion, FirmwareType, ReleaseChannel,
    UpgradeStatus, UpgradePolicy
)
from datetime import datetime


def test_ota_service():
    """测试 OTA 服务"""
    
    print("=" * 60)
    print("OTA 固件管理服务测试")
    print("=" * 60)
    
    # 初始化服务
    ota = OTAService(storage_path="./test_firmware")
    
    # 1. 添加固件版本
    print("\n【步骤1】添加固件版本...")
    
    # 添加稳定版
    v1 = FirmwareVersion(
        version_id="v1.0.0",
        version_name="RobotDog OS v1.0.0",
        build_number=100,
        firmware_type=FirmwareType.FULL,
        channel=ReleaseChannel.STABLE,
        file_url="https://firmware.robotdog.com/v1.0.0.bin",
        file_size=2048000,
        checksum_md5="abc123",
        checksum_sha256="def456",
        target_hardware="ESP32-S3",
        release_notes="初始稳定版本"
    )
    result = ota.add_firmware_version(v1)
    print(f"✅ 添加 v1.0.0: {result}")
    
    # 添加测试版
    v1_1_beta = FirmwareVersion(
        version_id="v1.1.0-beta",
        version_name="RobotDog OS v1.1.0 Beta",
        build_number=110,
        firmware_type=FirmwareType.FULL,
        channel=ReleaseChannel.BETA,
        file_url="https://firmware.robotdog.com/v1.1.0-beta.bin",
        file_size=2150000,
        checksum_md5="xyz789",
        checksum_sha256="uvw012",
        min_compatible_version="v1.0.0",
        target_hardware="ESP32-S3",
        release_notes="新增语音控制功能（测试版）",
        is_mandatory=False
    )
    result = ota.add_firmware_version(v1_1_beta)
    print(f"✅ 添加 v1.1.0-beta: {result}")
    
    # 添加新稳定版
    v1_2 = FirmwareVersion(
        version_id="v1.2.0",
        version_name="RobotDog OS v1.2.0",
        build_number=120,
        firmware_type=FirmwareType.FULL,
        channel=ReleaseChannel.STABLE,
        file_url="https://firmware.robotdog.com/v1.2.0.bin",
        file_size=2200000,
        checksum_md5="aaa111",
        checksum_sha256="bbb222",
        min_compatible_version="v1.0.0",
        target_hardware="ESP32-S3",
        release_notes="优化运动控制算法，修复已知问题",
        is_mandatory=True
    )
    result = ota.add_firmware_version(v1_2)
    print(f"✅ 添加 v1.2.0: {result}")
    
    # 2. 列出固件版本
    print("\n【步骤2】列出固件版本...")
    stable_versions = ota.list_firmware_versions(channel=ReleaseChannel.STABLE)
    print(f"📦 稳定版固件 (共 {len(stable_versions)} 个):")
    for v in stable_versions:
        mandatory = " [强制升级]" if v.is_mandatory else ""
        print(f"   - {v.version_name} (Build {v.build_number}){mandatory}")
        print(f"     大小: {v.file_size / 1024 / 1024:.2f} MB")
    
    beta_versions = ota.list_firmware_versions(channel=ReleaseChannel.BETA)
    print(f"\n📦 测试版固件 (共 {len(beta_versions)} 个):")
    for v in beta_versions:
        print(f"   - {v.version_name} (Build {v.build_number})")
    
    # 3. 检查更新
    print("\n【步骤3】检查更新...")
    
    test_cases = [
        ("robot_001", "v1.0.0", ReleaseChannel.STABLE),
        ("robot_002", "v1.1.0-beta", ReleaseChannel.BETA),
        ("robot_003", "v1.2.0", ReleaseChannel.STABLE),
    ]
    
    for robot_id, current_ver, channel in test_cases:
        print(f"\n🤖 {robot_id} (当前: {current_ver}, 渠道: {channel.value})")
        result = ota.check_update(robot_id, current_ver, channel)
        
        if result["has_update"]:
            latest = result.get("latest_version", {})
            mandatory = " [强制]" if result.get("is_mandatory") else ""
            print(f"   ✨ 有可用更新: {latest.get('version_name')}{mandatory}")
            print(f"   大小: {latest.get('file_size', 0) / 1024 / 1024:.2f} MB")
        else:
            print(f"   ✅ {result['message']}")
    
    # 4. 创建升级任务
    print("\n【步骤4】创建升级任务...")
    
    upgrade_result = ota.create_upgrade_task(
        robot_id="robot_001",
        from_version="v1.0.0",
        to_version="v1.2.0"
    )
    
    if upgrade_result["status"] == "success":
        task_id = upgrade_result["task_id"]
        print(f"✅ 升级任务创建成功: {task_id}")
        print(f"   下载地址: {upgrade_result['download_url']}")
        print(f"   文件大小: {upgrade_result['file_size'] / 1024 / 1024:.2f} MB")
        print(f"   MD5校验: {upgrade_result['checksum_md5']}")
        
        # 5. 模拟升级过程
        print("\n【步骤5】模拟升级过程...")
        
        # 下载中
        ota.update_task_status(
            task_id, 
            UpgradeStatus.DOWNLOADING, 
            progress=30,
            log="开始下载固件..."
        )
        print("   📥 下载中... 30%")
        
        # 下载完成
        ota.update_task_status(
            task_id,
            UpgradeStatus.VERIFYING,
            progress=60,
            log="固件下载完成，校验中..."
        )
        print("   🔍 校验中... 60%")
        
        # 安装中
        ota.update_task_status(
            task_id,
            UpgradeStatus.INSTALLING,
            progress=80,
            log="校验通过，开始安装..."
        )
        print("   📦 安装中... 80%")
        
        # 升级成功
        ota.update_task_status(
            task_id,
            UpgradeStatus.SUCCESS,
            progress=100,
            log="升级完成，重启中..."
        )
        print("   ✅ 升级成功! 100%")
        
        # 6. 查看升级任务详情
        print("\n【步骤6】查看升级任务详情...")
        task = ota.get_upgrade_task(task_id)
        print(f"📋 任务详情:")
        print(f"   任务ID: {task.task_id}")
        print(f"   机器人: {task.robot_id}")
        print(f"   版本: {task.from_version} → {task.to_version}")
        print(f"   状态: {task.status.value}")
        print(f"   进度: {task.progress}%")
        print(f"   开始时间: {task.started_at.strftime('%Y-%m-%d %H:%M:%S')}")
        print(f"   完成时间: {task.completed_at.strftime('%Y-%m-%d %H:%M:%S')}")
        print(f"\n   📝 升级日志:")
        for log in task.logs:
            print(f"      {log}")
    
    # 7. 创建失败的升级任务
    print("\n【步骤7】测试失败场景...")
    
    failed_result = ota.create_upgrade_task(
        robot_id="robot_002",
        from_version="v1.0.0",
        to_version="v1.2.0"
    )
    
    if failed_result["status"] == "success":
        failed_task_id = failed_result["task_id"]
        
        # 模拟下载失败
        ota.update_task_status(
            failed_task_id,
            UpgradeStatus.DOWNLOADING,
            progress=20,
            log="开始下载固件..."
        )
        
        ota.update_task_status(
            failed_task_id,
            UpgradeStatus.FAILED,
            progress=20,
            error_message="网络连接超时",
            log="下载失败: 网络连接超时"
        )
        
        print(f"❌ 升级失败: 网络连接超时")
        
        # 重试任务
        print("\n【步骤8】重试失败任务...")
        retry_result = ota.retry_failed_task(failed_task_id)
        if retry_result["status"] == "success":
            print(f"🔄 重试任务已创建")
            
            # 重试成功
            ota.update_task_status(
                failed_task_id,
                UpgradeStatus.DOWNLOADING,
                progress=50,
                log="重试下载..."
            )
            ota.update_task_status(
                failed_task_id,
                UpgradeStatus.SUCCESS,
                progress=100,
                log="重试成功"
            )
            print("✅ 重试成功!")
    
    # 9. 查看升级历史
    print("\n【步骤9】查看升级历史...")
    history = ota.get_robot_upgrade_history("robot_001", limit=10)
    print(f"📜 robot_001 升级历史 (共 {len(history)} 条):")
    for idx, task in enumerate(history, 1):
        status_icon = "✅" if task.status == UpgradeStatus.SUCCESS else "❌"
        print(f"   {idx}. {status_icon} {task.from_version} → {task.to_version}")
        print(f"      时间: {task.started_at.strftime('%Y-%m-%d %H:%M:%S')}")
        print(f"      状态: {task.status.value}")
    
    # 10. 统计信息
    print("\n【步骤10】统计信息...")
    stats = ota.get_statistics()
    print(f"📊 OTA 统计:")
    print(f"   固件版本总数: {stats['total_firmware_versions']}")
    print(f"   活跃版本数: {stats['active_versions']}")
    print(f"   渠道分布: {stats['versions_by_channel']}")
    print(f"   总升级次数: {stats['total_upgrades']}")
    print(f"   成功次数: {stats['successful_upgrades']}")
    print(f"   失败次数: {stats['failed_upgrades']}")
    print(f"   成功率: {stats['success_rate']}")
    print(f"   活跃升级任务: {stats['active_upgrade_tasks']}")
    
    # 11. 版本统计
    print("\n【步骤11】版本统计...")
    version_stats = ota.get_version_statistics("v1.2.0")
    if version_stats:
        print(f"📈 v1.2.0 统计:")
        print(f"   下载次数: {version_stats['download_count']}")
        print(f"   成功安装: {version_stats['success_count']}")
        print(f"   失败次数: {version_stats['failed_count']}")
        print(f"   成功率: {version_stats['success_rate']}")
        print(f"   当前用户数: {version_stats['current_users']}")
    
    # 12. 失败分析
    print("\n【步骤12】失败分析...")
    failure_analysis = ota.get_failure_analysis()
    print(f"❌ 失败分析:")
    print(f"   总失败次数: {failure_analysis['total_failed']}")
    if failure_analysis['error_types']:
        print(f"   错误类型分布:")
        for error, count in failure_analysis['error_types'].items():
            print(f"      - {error}: {count} 次")
    
    print("\n" + "=" * 60)
    print("✅ OTA 服务测试完成!")
    print("=" * 60)


if __name__ == "__main__":
    test_ota_service()
