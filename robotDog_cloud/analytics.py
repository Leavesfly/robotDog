import pandas as pd
import numpy as np
from typing import List, Dict
from datetime import datetime, timedelta

class DataAnalyzer:
    """数据分析工具类"""
    
    @staticmethod
    def battery_analysis(sensor_data: List[Dict]) -> Dict:
        """电池电量分析"""
        if not sensor_data:
            return {"error": "No data"}
        
        df = pd.DataFrame(sensor_data)
        df['timestamp'] = pd.to_datetime(df['timestamp'])
        df = df.sort_values('timestamp')
        
        battery = df['battery'].values
        
        # 基础统计
        stats = {
            "current": float(battery[-1]),
            "min": float(battery.min()),
            "max": float(battery.max()),
            "avg": float(battery.mean()),
            "std": float(battery.std()),
        }
        
        # 趋势分析（线性回归）
        x = np.arange(len(battery))
        z = np.polyfit(x, battery, 1)
        stats["trend_slope"] = float(z[0])
        stats["trend"] = "decreasing" if z[0] < 0 else "increasing"
        
        # 预测耗尽时间
        if z[0] < 0:
            time_to_empty = -battery[-1] / z[0]  # 剩余周期数
            time_per_sample = (df['timestamp'].iloc[-1] - df['timestamp'].iloc[0]).total_seconds() / len(battery)
            stats["estimated_time_to_empty_seconds"] = float(time_to_empty * time_per_sample)
        
        return stats
    
    @staticmethod
    def imu_stability_analysis(sensor_data: List[Dict]) -> Dict:
        """IMU稳定性分析"""
        if not sensor_data:
            return {"error": "No data"}
        
        df = pd.DataFrame(sensor_data)
        
        pitch = df['pitch'].values
        roll = df['roll'].values
        yaw = df['yaw'].values
        
        return {
            "pitch_std": float(np.std(pitch)),
            "roll_std": float(np.std(roll)),
            "yaw_std": float(np.std(yaw)),
            "pitch_range": float(pitch.max() - pitch.min()),
            "roll_range": float(roll.max() - roll.min()),
            "yaw_range": float(yaw.max() - yaw.min()),
            "stability_score": DataAnalyzer._calculate_stability_score(pitch, roll, yaw)
        }
    
    @staticmethod
    def _calculate_stability_score(pitch, roll, yaw) -> float:
        """计算稳定性得分（0-100）"""
        # 基于标准差的稳定性评分
        max_std = 10.0  # 最大可接受标准差（度）
        pitch_score = max(0, 100 - (np.std(pitch) / max_std) * 100)
        roll_score = max(0, 100 - (np.std(roll) / max_std) * 100)
        yaw_score = max(0, 100 - (np.std(yaw) / max_std) * 100)
        
        return float((pitch_score + roll_score + yaw_score) / 3)
    
    @staticmethod
    def command_analysis(command_logs: List[Dict]) -> Dict:
        """指令执行分析"""
        if not command_logs:
            return {"error": "No data"}
        
        df = pd.DataFrame(command_logs)
        
        total = len(df)
        success_count = df['success'].sum()
        
        # 按指令类型分组
        by_command = df.groupby('command').agg({
            'success': ['sum', 'count'],
            'response_time_ms': 'mean'
        }).to_dict('index')
        
        return {
            "total_commands": int(total),
            "success_count": int(success_count),
            "success_rate": float(success_count / total),
            "avg_response_time_ms": float(df['response_time_ms'].mean()),
            "by_command": {
                cmd: {
                    "count": int(stats['success']['count']),
                    "success_rate": float(stats['success']['sum'] / stats['success']['count']),
                    "avg_response_time_ms": float(stats['response_time_ms']['mean'])
                }
                for cmd, stats in by_command.items()
            }
        }
    
    @staticmethod
    def usage_pattern_analysis(command_logs: List[Dict]) -> Dict:
        """使用模式分析"""
        if not command_logs:
            return {"error": "No data"}
        
        df = pd.DataFrame(command_logs)
        df['timestamp'] = pd.to_datetime(df['timestamp'])
        df['hour'] = df['timestamp'].dt.hour
        
        # 活跃时段
        hourly_counts = df.groupby('hour').size().to_dict()
        
        # 最常用指令
        top_commands = df['command'].value_counts().head(5).to_dict()
        
        return {
            "hourly_usage": {int(k): int(v) for k, v in hourly_counts.items()},
            "peak_hour": int(max(hourly_counts, key=hourly_counts.get)),
            "top_commands": {str(k): int(v) for k, v in top_commands.items()},
            "total_sessions": DataAnalyzer._estimate_sessions(df)
        }
    
    @staticmethod
    def _estimate_sessions(df: pd.DataFrame) -> int:
        """估算会话数（超过5分钟间隔算新会话）"""
        df = df.sort_values('timestamp')
        time_diffs = df['timestamp'].diff()
        
        # 超过5分钟的间隔算新会话
        session_breaks = (time_diffs > timedelta(minutes=5)).sum()
        return int(session_breaks + 1)
    
    @staticmethod
    def anomaly_detection(sensor_data: List[Dict]) -> Dict:
        """异常检测"""
        if not sensor_data:
            return {"error": "No data"}
        
        df = pd.DataFrame(sensor_data)
        
        anomalies = []
        
        # 电池异常（突降）
        battery = df['battery'].values
        battery_diff = np.diff(battery)
        if np.any(battery_diff < -0.05):  # 单次降幅超过5%
            anomalies.append({
                "type": "battery_sudden_drop",
                "severity": "warning"
            })
        
        # IMU异常（剧烈抖动）
        for axis in ['pitch', 'roll', 'yaw']:
            values = df[axis].values
            if np.std(values) > 20:  # 标准差超过20度
                anomalies.append({
                    "type": f"{axis}_instability",
                    "severity": "critical"
                })
        
        return {
            "anomaly_count": len(anomalies),
            "anomalies": anomalies
        }
