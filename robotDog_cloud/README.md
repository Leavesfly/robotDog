# Robot Dog Cloud Service

基于FastAPI的机器狗云端数据分析与管理服务。

## 功能特性

### 1. 数据采集
- 传感器数据上传（电池/IMU/温度/电流）
- 指令日志记录
- 遥测数据采集
- 机器人注册管理

### 2. 数据分析
- **电池分析**：趋势预测、耗尽时间估算
- **稳定性分析**：IMU抖动检测、稳定性评分
- **性能分析**：指令成功率、响应时间
- **使用模式**：活跃时段、高频指令
- **异常检测**：突发故障识别

### 3. 实时通信
- WebSocket实时数据推送
- 多机器人并发连接管理
- 状态广播

### 4. 数据存储
- PostgreSQL持久化存储
- SQLAlchemy ORM
- 时序数据索引优化

## 技术栈

- **Web框架**：FastAPI 0.109
- **ASGI服务器**：Uvicorn
- **数据库**：PostgreSQL + SQLAlchemy
- **数据分析**：pandas, numpy
- **实时通信**：WebSocket
- **时序数据库**（可选）：InfluxDB
- **监控**：Prometheus

## 快速开始

### 安装依赖
```bash
cd robotDog_cloud
pip install -r requirements.txt
```

### 配置数据库
```bash
# PostgreSQL
createdb robotdog

# 或使用SQLite（开发环境）
# 修改database.py中的DATABASE_URL
```

### 启动服务
```bash
# 开发模式
uvicorn main:app --reload --host 0.0.0.0 --port 8000

# 生产模式
uvicorn main:app --host 0.0.0.0 --port 8000 --workers 4
```

### 访问API文档
- Swagger UI: http://localhost:8000/docs
- ReDoc: http://localhost:8000/redoc

## API端点

### 机器人管理
- `POST /api/robots/register` - 注册机器人
- `GET /api/robots` - 获取所有机器人
- `GET /api/robots/{robot_id}` - 获取单个机器人

### 数据上传
- `POST /api/sensors/upload` - 上传传感器数据
- `POST /api/commands/log` - 记录指令日志
- `POST /api/telemetry/upload` - 上传遥测数据

### 数据查询
- `GET /api/sensors/{robot_id}` - 查询传感器历史
- `GET /api/commands/{robot_id}` - 查询指令日志
- `GET /api/telemetry/{robot_id}` - 查询遥测数据

### 数据分析
- `GET /api/analytics/{robot_id}/battery` - 电池分析
- `GET /api/analytics/{robot_id}/performance` - 性能分析

### WebSocket
- `ws://localhost:8000/ws/{robot_id}` - 实时数据流

## 数据模型

### 传感器数据
```json
{
  "robot_id": "dog_001",
  "timestamp": "2025-12-27T00:00:00Z",
  "battery": 0.85,
  "pitch": 2.5,
  "roll": -1.2,
  "yaw": 15.3,
  "temperature": 45.2,
  "current": 1.5
}
```

### 指令日志
```json
{
  "robot_id": "dog_001",
  "timestamp": "2025-12-27T00:00:00Z",
  "command": "forward",
  "params": {"speed": 50},
  "success": true,
  "response_time_ms": 120
}
```

## 部署

### Docker部署
```bash
# 构建镜像
docker build -t robotdog-cloud .

# 运行容器
docker run -d -p 8000:8000 \
  -e DATABASE_URL=postgresql://user:pass@db:5432/robotdog \
  robotdog-cloud
```

### Kubernetes部署
```bash
kubectl apply -f k8s/deployment.yaml
```

## 监控与运维

### 健康检查
```bash
curl http://localhost:8000/health
```

### Prometheus指标
```bash
curl http://localhost:8000/metrics
```

## 扩展功能

1. **时序数据库集成**：InfluxDB用于高效时序数据存储
2. **Redis缓存**：提升热数据查询性能
3. **任务队列**：Celery异步处理数据分析任务
4. **告警系统**：异常检测自动推送告警
5. **数据可视化**：Grafana仪表盘

## 开发计划

- [ ] 用户认证与权限管理
- [ ] 多租户支持
- [ ] 数据导出功能（CSV/Excel）
- [ ] 高级分析算法（机器学习预测）
- [ ] 移动端推送通知
