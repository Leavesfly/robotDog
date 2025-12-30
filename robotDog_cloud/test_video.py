"""
视频流处理与存储服务测试脚本
"""

import asyncio
from video_service import (
    VideoService, VideoFormat, VideoQuality, EventType, VideoSearchQuery
)
from datetime import datetime, timedelta


async def test_video_service():
    """测试视频服务"""
    
    print("=" * 60)
    print("视频流处理与存储服务测试")
    print("=" * 60)
    
    # 初始化服务
    video = VideoService(storage_path="./test_video_storage")
    
    # 1. 创建视频流
    print("\n【步骤1】创建视频流...")
    stream_id = video.create_stream(
        robot_id="robot_001",
        format=VideoFormat.H264,
        quality=VideoQuality.HIGH
    )
    print(f"✅ 视频流创建成功: {stream_id}")
    
    # 2. 模拟接收视频帧
    print("\n【步骤2】接收视频帧...")
    for i in range(5):
        frame_data = b"fake_frame_data_" + str(i).encode()
        result = await video.receive_frame(stream_id, frame_data)
        if result["status"] == "success":
            print(f"   📹 第{i+1}帧已接收 (总计: {result['frames_received']} 帧)")
    
    # 3. 开始录制
    print("\n【步骤3】开始录制...")
    record_result = video.start_recording(
        stream_id=stream_id,
        event_type=EventType.MANUAL_RECORD
    )
    
    if record_result["status"] == "success":
        clip_id = record_result["clip_id"]
        event_id = record_result["event_id"]
        print(f"✅ 录制已开始")
        print(f"   片段ID: {clip_id}")
        print(f"   事件ID: {event_id}")
        
        # 模拟录制过程中接收更多帧
        print("\n   录制中...")
        for i in range(10):
            frame_data = b"recording_frame_" + str(i).encode()
            await video.receive_frame(stream_id, frame_data)
        print(f"   📹 已接收 10 帧录制数据")
        
        # 4. 停止录制
        print("\n【步骤4】停止录制...")
        duration_ms = 5000  # 5秒
        file_size = 1024 * 512  # 512KB
        
        stop_result = video.stop_recording(
            stream_id=stream_id,
            duration_ms=duration_ms,
            file_size=file_size
        )
        
        if stop_result["status"] == "success":
            print(f"✅ 录制已停止")
            print(f"   时长: {stop_result['duration_ms'] / 1000:.1f} 秒")
            print(f"   大小: {stop_result['file_size'] / 1024:.1f} KB")
    
    # 5. 创建更多视频片段（不同事件类型）
    print("\n【步骤5】创建多个事件视频...")
    
    event_scenarios = [
        (EventType.OBJECT_DETECTED, "检测到物体", 3000, 256 * 1024),
        (EventType.PERSON_DETECTED, "检测到人员", 4000, 384 * 1024),
        (EventType.MOTION_DETECTED, "检测到运动", 2000, 128 * 1024),
        (EventType.FALL_DETECTED, "检测到跌倒", 5000, 512 * 1024),
    ]
    
    for event_type, desc, duration, size in event_scenarios:
        # 创建新流
        test_stream = video.create_stream("robot_001", VideoFormat.H264, VideoQuality.MEDIUM)
        
        # 开始录制
        video.start_recording(test_stream, event_type)
        
        # 停止录制
        video.stop_recording(test_stream, duration, size)
        
        print(f"   ✅ {desc} - {duration/1000}秒, {size/1024:.0f}KB")
        
        # 关闭流
        video.close_stream(test_stream)
    
    # 6. 查看视频片段列表
    print("\n【步骤6】查看视频片段列表...")
    clips = video.list_clips(robot_id="robot_001", limit=10)
    print(f"📼 robot_001 的视频片段 (共 {len(clips)} 个):")
    
    for idx, clip in enumerate(clips, 1):
        print(f"\n   [{idx}] {clip.clip_id}")
        print(f"       时长: {clip.duration_ms / 1000:.1f} 秒")
        print(f"       大小: {clip.file_size / 1024:.1f} KB")
        print(f"       质量: {clip.quality.value} ({clip.resolution})")
        print(f"       时间: {clip.start_time.strftime('%Y-%m-%d %H:%M:%S')}")
    
    # 7. 查看事件列表
    print("\n【步骤7】查看事件列表...")
    events = video.list_events(robot_id="robot_001", limit=20)
    print(f"🎯 robot_001 的事件 (共 {len(events)} 个):")
    
    event_icons = {
        EventType.MANUAL_RECORD: "📹",
        EventType.OBJECT_DETECTED: "📦",
        EventType.PERSON_DETECTED: "👤",
        EventType.MOTION_DETECTED: "🏃",
        EventType.FALL_DETECTED: "⚠️",
        EventType.COLLISION: "💥",
        EventType.LOW_BATTERY: "🔋",
        EventType.ERROR: "❌"
    }
    
    for idx, event in enumerate(events, 1):
        icon = event_icons.get(event.event_type, "📌")
        print(f"   {idx}. {icon} {event.event_type.value}")
        print(f"      时间: {event.timestamp.strftime('%H:%M:%S')}")
        if event.clip_id:
            print(f"      关联片段: {event.clip_id}")
    
    # 8. 按事件类型过滤
    print("\n【步骤8】按事件类型过滤...")
    person_events = video.list_events(
        robot_id="robot_001",
        event_type=EventType.PERSON_DETECTED
    )
    print(f"👤 人员检测事件 (共 {len(person_events)} 个):")
    for event in person_events:
        print(f"   - {event.timestamp.strftime('%H:%M:%S')}")
    
    # 9. 测试视频检索
    print("\n【步骤9】测试视频检索...")
    
    # 检索所有视频
    query1 = VideoSearchQuery(robot_id="robot_001", limit=10)
    results1 = video.search_videos(query1)
    print(f"🔍 所有视频: {len(results1)} 个")
    
    # 检索特定事件类型
    query2 = VideoSearchQuery(
        robot_id="robot_001",
        event_type=EventType.PERSON_DETECTED,
        limit=10
    )
    results2 = video.search_videos(query2)
    print(f"🔍 人员检测视频: {len(results2)} 个")
    
    # 检索特定时长范围
    query3 = VideoSearchQuery(
        robot_id="robot_001",
        min_duration_ms=3000,
        max_duration_ms=6000,
        limit=10
    )
    results3 = video.search_videos(query3)
    print(f"🔍 3-6秒视频: {len(results3)} 个")
    
    if results3:
        print(f"\n   检索结果详情:")
        for idx, result in enumerate(results3[:3], 1):
            clip_info = result["clip"]
            events_info = result["events"]
            print(f"   [{idx}] {clip_info['clip_id']}")
            print(f"       时长: {clip_info['duration_ms'] / 1000:.1f}秒")
            print(f"       关联事件: {len(events_info)} 个")
            for event in events_info:
                print(f"         - {event['event_type']}")
    
    # 10. 创建自定义事件
    print("\n【步骤10】创建自定义事件...")
    
    custom_event_id = video.create_event(
        robot_id="robot_001",
        event_type=EventType.COLLISION,
        confidence=0.95,
        metadata={
            "obstacle": "wall",
            "speed": "0.3 m/s",
            "position": {"x": 1.5, "y": 2.3}
        },
        tags=["collision", "navigation", "safety"]
    )
    
    print(f"✅ 自定义事件已创建: {custom_event_id}")
    
    custom_event = video.get_event(custom_event_id)
    if custom_event:
        print(f"   类型: {custom_event.event_type.value}")
        print(f"   置信度: {custom_event.confidence}")
        print(f"   元数据: {custom_event.metadata}")
        print(f"   标签: {custom_event.tags}")
    
    # 11. 统计信息
    print("\n【步骤11】统计信息...")
    stats = video.get_statistics()
    print(f"📊 视频服务统计:")
    print(f"   总片段数: {stats['total_clips']}")
    print(f"   总事件数: {stats['total_events']}")
    print(f"   存储空间: {stats['total_storage_mb']:.2f} MB")
    print(f"   活跃流: {stats['active_streams']}")
    print(f"   录制中流: {stats['recording_streams']}")
    
    if stats['events_by_type']:
        print(f"\n   事件类型分布:")
        for event_type, count in stats['events_by_type'].items():
            icon = event_icons.get(EventType(event_type), "📌")
            print(f"      {icon} {event_type}: {count}")
    
    # 12. 机器人统计
    print("\n【步骤12】机器人视频统计...")
    robot_stats = video.get_robot_statistics("robot_001")
    print(f"🤖 robot_001 统计:")
    print(f"   总片段数: {robot_stats['total_clips']}")
    print(f"   总事件数: {robot_stats['total_events']}")
    print(f"   总时长: {robot_stats['total_duration_seconds']:.1f} 秒")
    print(f"   存储空间: {robot_stats['total_storage_mb']:.2f} MB")
    print(f"   平均片段时长: {robot_stats['avg_clip_duration_seconds']:.1f} 秒")
    
    if robot_stats['event_distribution']:
        print(f"\n   事件分布:")
        for event_type, count in robot_stats['event_distribution'].items():
            icon = event_icons.get(EventType(event_type), "📌")
            print(f"      {icon} {event_type}: {count}")
    
    # 13. 删除视频片段
    print("\n【步骤13】删除视频片段...")
    if clips:
        clip_to_delete = clips[0]
        success = video.delete_clip(clip_to_delete.clip_id)
        if success:
            print(f"✅ 已删除片段: {clip_to_delete.clip_id}")
            print(f"   释放空间: {clip_to_delete.file_size / 1024:.1f} KB")
    
    # 14. 清理旧视频
    print("\n【步骤14】清理旧视频...")
    cleanup_result = video.cleanup_old_videos(days=0)  # 清理所有视频（测试用）
    print(f"🗑️  清理结果:")
    print(f"   删除片段数: {cleanup_result['deleted_count']}")
    print(f"   释放空间: {cleanup_result['freed_space_mb']:.2f} MB")
    
    # 15. 关闭流
    print("\n【步骤15】关闭视频流...")
    video.close_stream(stream_id)
    print(f"✅ 视频流已关闭: {stream_id}")
    
    print("\n" + "=" * 60)
    print("✅ 视频服务测试完成!")
    print("=" * 60)


if __name__ == "__main__":
    asyncio.run(test_video_service())
