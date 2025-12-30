"""
RAG 服务测试脚本
"""

import asyncio
from rag_service import RAGService, Document, SearchQuery
from datetime import datetime


async def test_rag_service():
    """测试 RAG 服务"""
    
    print("=" * 60)
    print("RAG 服务测试")
    print("=" * 60)
    
    # 初始化服务
    rag = RAGService(embedding_dim=768)
    
    # 1. 初始化知识库
    print("\n【步骤1】初始化知识库...")
    result = await rag.initialize_knowledge_base()
    print(f"✅ 初始化完成: {result}")
    
    # 2. 添加自定义文档
    print("\n【步骤2】添加自定义文档...")
    custom_doc = Document(
        doc_id="custom_tips",
        title="机器狗使用技巧",
        content="""
        机器狗的高级使用技巧：
        
        1. 节能模式：在电量低于30%时，建议启用节能模式，降低运动速度。
        2. 稳定性提升：在不平坦地面上行走时，可以降低重心高度。
        3. 避障策略：启用自动避障后，机器狗会在检测到障碍物时自动减速或绕行。
        4. 语音命令：支持自定义语音命令，可以通过APP进行配置。
        5. 定时任务：可以设置定时巡逻或充电任务。
        """,
        category="tips",
        tags=["使用技巧", "高级功能", "节能", "避障"]
    )
    
    result = await rag.add_document(custom_doc)
    print(f"✅ 文档添加完成: {result}")
    
    # 3. 查询统计信息
    print("\n【步骤3】查询统计信息...")
    stats = rag.get_statistics()
    print(f"📊 知识库统计:")
    print(f"   - 总文档数: {stats['total_documents']}")
    print(f"   - 总分块数: {stats['total_chunks']}")
    print(f"   - 文档分类: {stats['categories']}")
    print(f"   - 平均分块数: {stats['avg_chunks_per_doc']:.2f}")
    
    # 4. 测试检索
    print("\n【步骤4】测试检索功能...")
    test_queries = [
        "如何控制机器人移动？",
        "电池电量不足怎么办？",
        "传感器有哪些类型？",
        "机器人无法移动怎么排查？"
    ]
    
    for query_text in test_queries:
        print(f"\n🔍 查询: \"{query_text}\"")
        
        query = SearchQuery(
            query=query_text,
            top_k=3,
            min_score=0.0
        )
        
        results = await rag.search(query)
        
        if results:
            print(f"   找到 {len(results)} 个相关结果:")
            for idx, result in enumerate(results, 1):
                print(f"\n   [{idx}] 文档ID: {result.doc_id}")
                print(f"       相关度: {result.score:.4f}")
                print(f"       内容片段: {result.content[:100]}...")
        else:
            print("   ❌ 未找到相关结果")
    
    # 5. 测试 RAG 上下文构建
    print("\n【步骤5】测试 RAG 上下文构建...")
    question = "机器人的运动控制方法有哪些参数？"
    print(f"问题: {question}")
    
    context = await rag.build_rag_context(question, top_k=3)
    print(f"\n📄 RAG 上下文:")
    print(f"   - 检索到的文档数: {context.total_chunks}")
    print(f"\n上下文内容:")
    print("-" * 60)
    print(context.context_text)
    print("-" * 60)
    
    # 6. 测试文档管理
    print("\n【步骤6】测试文档管理...")
    docs = rag.list_documents(limit=10)
    print(f"📚 文档列表 (共 {len(docs)} 个):")
    for doc in docs:
        print(f"   - [{doc.category}] {doc.title} (ID: {doc.doc_id})")
        print(f"     标签: {', '.join(doc.tags)}")
    
    # 7. 测试分类检索
    print("\n【步骤7】测试分类检索...")
    manual_docs = rag.list_documents(category="manual")
    print(f"📖 手册类文档 (共 {len(manual_docs)} 个):")
    for doc in manual_docs:
        print(f"   - {doc.title}")
    
    # 8. 测试标签检索
    print("\n【步骤8】测试标签检索...")
    tag_docs = rag.list_documents(tags=["运动控制"])
    print(f"🏷️  包含'运动控制'标签的文档 (共 {len(tag_docs)} 个):")
    for doc in tag_docs:
        print(f"   - {doc.title}")
    
    print("\n" + "=" * 60)
    print("✅ RAG 服务测试完成!")
    print("=" * 60)


if __name__ == "__main__":
    asyncio.run(test_rag_service())
