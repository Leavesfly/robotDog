from sqlalchemy import create_engine, Column, Integer, String, Float, DateTime, Boolean, JSON
from sqlalchemy.ext.declarative import declarative_base
from sqlalchemy.orm import sessionmaker
from datetime import datetime

# 数据库配置
DATABASE_URL = "postgresql://user:password@localhost/robotdog"
# SQLite用于开发
# DATABASE_URL = "sqlite:///./robotdog.db"

engine = create_engine(DATABASE_URL)
SessionLocal = sessionmaker(autocommit=False, autoflush=False, bind=engine)
Base = declarative_base()

# ============ 数据库模型 ============

class Robot(Base):
    __tablename__ = "robots"
    
    id = Column(Integer, primary_key=True, index=True)
    robot_id = Column(String, unique=True, index=True)
    name = Column(String)
    model = Column(String)
    firmware_version = Column(String)
    registered_at = Column(DateTime, default=datetime.utcnow)
    last_seen = Column(DateTime, default=datetime.utcnow)

class SensorRecord(Base):
    __tablename__ = "sensor_records"
    
    id = Column(Integer, primary_key=True, index=True)
    robot_id = Column(String, index=True)
    timestamp = Column(DateTime, index=True)
    battery = Column(Float)
    pitch = Column(Float)
    roll = Column(Float)
    yaw = Column(Float)
    temperature = Column(Float, nullable=True)
    current = Column(Float, nullable=True)

class Command(Base):
    __tablename__ = "commands"
    
    id = Column(Integer, primary_key=True, index=True)
    robot_id = Column(String, index=True)
    timestamp = Column(DateTime, index=True)
    command = Column(String)
    params = Column(JSON, nullable=True)
    success = Column(Boolean)
    response_time_ms = Column(Integer)

class Telemetry(Base):
    __tablename__ = "telemetry"
    
    id = Column(Integer, primary_key=True, index=True)
    robot_id = Column(String, index=True)
    timestamp = Column(DateTime, index=True)
    location = Column(JSON, nullable=True)
    velocity = Column(JSON, nullable=True)
    state = Column(String)

# 创建所有表
def init_db():
    Base.metadata.create_all(bind=engine)

# 获取数据库会话
def get_db():
    db = SessionLocal()
    try:
        yield db
    finally:
        db.close()
