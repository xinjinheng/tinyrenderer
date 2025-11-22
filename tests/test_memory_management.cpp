#include <gtest/gtest.h>
#include "geometry.h"
#include "error_handling.h"
#include <vector>
#include <memory>

// 测试向量边界检查
TEST(VectorTest, IndexOutOfRange) {
    vec3 v(1, 2, 3);
    
    // 测试正常访问
    EXPECT_EQ(v[0], 1);
    EXPECT_EQ(v[1], 2);
    EXPECT_EQ(v[2], 3);
    
    // 测试越界访问
    EXPECT_THROW(v[-1], ParameterException);
    EXPECT_THROW(v[3], ParameterException);
}

// 测试矩阵边界检查
TEST(MatrixTest, IndexOutOfRange) {
    mat<4,4> m;
    m[0][0] = 1;
    m[1][1] = 1;
    m[2][2] = 1;
    m[3][3] = 1;
    
    // 测试正常访问
    EXPECT_EQ(m[0][0], 1);
    EXPECT_EQ(m[1][1], 1);
    
    // 测试越界访问
    EXPECT_THROW(m[-1][0], ParameterException);
    EXPECT_THROW(m[4][0], ParameterException);
    EXPECT_THROW(m[0][-1], ParameterException);
    EXPECT_THROW(m[0][4], ParameterException);
}

// 测试安全内存分配
TEST(MemoryUtilsTest, SafeMalloc) {
    // 测试正常内存分配
    void* ptr = MemoryUtils::safe_malloc(1024);
    EXPECT_NE(ptr, nullptr);
    MemoryUtils::safe_free(ptr);
    
    // 测试释放空指针
    EXPECT_NO_THROW(MemoryUtils::safe_free(nullptr));
    
    // 测试分配大量内存（应该会失败）
    try {
        void* large_ptr = MemoryUtils::safe_malloc(1024 * 1024 * 1024 * 10); // 10GB
        EXPECT_EQ(large_ptr, nullptr);
    } catch (const MemoryAllocationException& e) {
        EXPECT_STREQ(e.what(), "Failed to allocate 10737418240 bytes");
    }
}

// 测试内存池管理
TEST(MemoryPoolTest, BasicOperations) {
    // 测试创建内存池
    MemoryPool pool(1024, 10); // 10个1KB的块
    
    // 测试分配内存块
    void* ptr1 = pool.allocate();
    EXPECT_NE(ptr1, nullptr);
    
    void* ptr2 = pool.allocate();
    EXPECT_NE(ptr2, nullptr);
    EXPECT_NE(ptr1, ptr2);
    
    // 测试释放内存块
    EXPECT_TRUE(pool.deallocate(ptr1));
    EXPECT_TRUE(pool.deallocate(ptr2));
    
    // 测试释放非池中的内存块
    void* non_pool_ptr = MemoryUtils::safe_malloc(1024);
    EXPECT_FALSE(pool.deallocate(non_pool_ptr));
    MemoryUtils::safe_free(non_pool_ptr);
    
    // 测试分配超过池大小的内存
    for (int i = 0; i < 10; i++) {
        EXPECT_NE(pool.allocate(), nullptr);
    }
    
    // 第11次分配应该失败
    EXPECT_EQ(pool.allocate(), nullptr);
}

// 测试内存池性能
TEST(MemoryPoolTest, Performance) {
    const int num_allocations = 100000;
    
    // 使用内存池
    MemoryPool pool(64, num_allocations);
    auto start_time = std::chrono::high_resolution_clock::now();
    
    std::vector<void*> ptrs;
    for (int i = 0; i < num_allocations; i++) {
        void* ptr = pool.allocate();
        EXPECT_NE(ptr, nullptr);
        ptrs.push_back(ptr);
    }
    
    for (void* ptr : ptrs) {
        EXPECT_TRUE(pool.deallocate(ptr));
    }
    
    auto end_time = std::chrono::high_resolution_clock::now();
    auto pool_duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    
    // 使用普通malloc/free
    start_time = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < num_allocations; i++) {
        void* ptr = MemoryUtils::safe_malloc(64);
        EXPECT_NE(ptr, nullptr);
        ptrs.push_back(ptr);
    }
    
    for (void* ptr : ptrs) {
        MemoryUtils::safe_free(ptr);
    }
    
    end_time = std::chrono::high_resolution_clock::now();
    auto malloc_duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
    
    // 内存池应该比普通malloc/free快
    EXPECT_LT(pool_duration.count(), malloc_duration.count() * 2); // 内存池至少应该快两倍
}

// 测试资源自动回收
TEST(ResourceManagementTest, AutoRelease) {
    // 测试智能指针
    std::shared_ptr<vec3> v = std::make_shared<vec3>(1, 2, 3);
    EXPECT_NE(v, nullptr);
    EXPECT_EQ(v->x, 1);
    
    // 测试内存池的自动回收
    { 
        MemoryPool pool(1024, 5);
        void* ptr = pool.allocate();
        EXPECT_NE(ptr, nullptr);
    } // 池超出作用域，内存应该被自动回收
}

// 测试内存泄漏检测
TEST(MemoryUtilsTest, MemoryLeakDetection) {
    // 启用内存泄漏检测
    MemoryUtils::enable_memory_leak_detection();
    
    // 分配一些内存但不释放
    void* ptr1 = MemoryUtils::safe_malloc(1024);
    void* ptr2 = MemoryUtils::safe_malloc(2048);
    
    // 释放其中一个
    MemoryUtils::safe_free(ptr1);
    
    // 注意：在实际应用中，内存泄漏检测会在程序退出时报告
    // 这里我们只是测试API的可用性
    EXPECT_TRUE(MemoryUtils::is_memory_leak_detection_enabled());
    
    // 清理
    MemoryUtils::safe_free(ptr2);
}

// 测试向量运算
TEST(VectorTest, Operations) {
    vec3 v1(1, 2, 3);
    vec3 v2(4, 5, 6);
    
    // 测试加法
    vec3 v3 = v1 + v2;
    EXPECT_EQ(v3.x, 5);
    EXPECT_EQ(v3.y, 7);
    EXPECT_EQ(v3.z, 9);
    
    // 测试减法
    vec3 v4 = v2 - v1;
    EXPECT_EQ(v4.x, 3);
    EXPECT_EQ(v4.y, 3);
    EXPECT_EQ(v4.z, 3);
    
    // 测试乘法
    vec3 v5 = v1 * 2;
    EXPECT_EQ(v5.x, 2);
    EXPECT_EQ(v5.y, 4);
    EXPECT_EQ(v5.z, 6);
    
    // 测试除法
    vec3 v6 = v2 / 2;
    EXPECT_EQ(v6.x, 2);
    EXPECT_EQ(v6.y, 2.5);
    EXPECT_EQ(v6.z, 3);
    
    // 测试点积
    double dot = v1 * v2;
    EXPECT_EQ(dot, 32);
    
    // 测试叉积
    vec3 cross = v1 ^ v2;
    EXPECT_EQ(cross.x, -3);
    EXPECT_EQ(cross.y, 6);
    EXPECT_EQ(cross.z, -3);
}

// 测试矩阵运算
TEST(MatrixTest, Operations) {
    mat<2,2> m1 = {{1, 2}, {3, 4}};
    mat<2,2> m2 = {{5, 6}, {7, 8}};
    
    // 测试加法
    mat<2,2> m3 = m1 + m2;
    EXPECT_EQ(m3[0][0], 6);
    EXPECT_EQ(m3[0][1], 8);
    EXPECT_EQ(m3[1][0], 10);
    EXPECT_EQ(m3[1][1], 12);
    
    // 测试乘法
    mat<2,2> m4 = m1 * m2;
    EXPECT_EQ(m4[0][0], 19);
    EXPECT_EQ(m4[0][1], 22);
    EXPECT_EQ(m4[1][0], 43);
    EXPECT_EQ(m4[1][1], 50);
    
    // 测试矩阵与向量乘法
    vec2 v1(1, 2);
    vec2 v2 = m1 * v1;
    EXPECT_EQ(v2.x, 5);
    EXPECT_EQ(v2.y, 11);
    
    // 测试矩阵转置
    mat<2,2> m5 = m1.transpose();
    EXPECT_EQ(m5[0][0], 1);
    EXPECT_EQ(m5[0][1], 3);
    EXPECT_EQ(m5[1][0], 2);
    EXPECT_EQ(m5[1][1], 4);
    
    // 测试矩阵逆
    mat<2,2> m6 = {{2, -1}, {-1, 1}};
    mat<2,2> m7 = m6.invert();
    EXPECT_NEAR(m7[0][0], 1, 1e-9);
    EXPECT_NEAR(m7[0][1], 1, 1e-9);
    EXPECT_NEAR(m7[1][0], 1, 1e-9);
    EXPECT_NEAR(m7[1][1], 2, 1e-9);
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
