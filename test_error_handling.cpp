#include <gtest/gtest.h>
#include "error_handling.h"

// 测试文件操作工具类
TEST(FileUtilsTest, IsValidPath) {
    // 有效路径
    EXPECT_TRUE(FileUtils::is_valid_path("test.obj"));
    EXPECT_TRUE(FileUtils::is_valid_path("../test.obj"));
    EXPECT_TRUE(FileUtils::is_valid_path("c:\\test.obj"));
    EXPECT_TRUE(FileUtils::is_valid_path("/home/user/test.obj"));
    
    // 无效路径
    EXPECT_FALSE(FileUtils::is_valid_path(""));
    EXPECT_FALSE(FileUtils::is_valid_path("test|obj"));
    EXPECT_FALSE(FileUtils::is_valid_path("test*obj"));
    EXPECT_FALSE(FileUtils::is_valid_path("test?obj"));
    EXPECT_FALSE(FileUtils::is_valid_path("test<obj"));
    EXPECT_FALSE(FileUtils::is_valid_path("test>obj"));
    EXPECT_FALSE(FileUtils::is_valid_path("test:obj"));
    EXPECT_FALSE(FileUtils::is_valid_path("test\"obj"));
    EXPECT_FALSE(FileUtils::is_valid_path("test/obj"));
    EXPECT_FALSE(FileUtils::is_valid_path("test\\obj"));
}

TEST(FileUtilsTest, FileExists) {
    // 测试文件是否存在
    EXPECT_TRUE(FileUtils::file_exists("CMakeLists.txt"));
    EXPECT_FALSE(FileUtils::file_exists("non_existent_file.obj"));
}

TEST(FileUtilsTest, IsFileReadable) {
    // 测试文件是否可读
    EXPECT_TRUE(FileUtils::is_file_readable("CMakeLists.txt"));
    EXPECT_FALSE(FileUtils::is_file_readable("non_existent_file.obj"));
}

TEST(FileUtilsTest, IsFileWritable) {
    // 测试文件是否可写
    EXPECT_TRUE(FileUtils::is_file_writable(".")); // 当前目录应该可写
    EXPECT_FALSE(FileUtils::is_file_writable("non_existent_directory/non_existent_file.obj"));
}

// 测试内存管理工具类
TEST(MemoryUtilsTest, SafeMalloc) {
    // 测试安全内存分配
    int* p = static_cast<int*>(MemoryUtils::safe_malloc(sizeof(int)));
    EXPECT_NE(p, nullptr);
    *p = 42;
    EXPECT_EQ(*p, 42);
    MemoryUtils::safe_free(p);
    
    // 测试分配大块内存
    char* large_p = static_cast<char*>(MemoryUtils::safe_malloc(1024 * 1024 * 100)); // 100MB
    EXPECT_NE(large_p, nullptr);
    MemoryUtils::safe_free(large_p);
}

TEST(MemoryUtilsTest, CheckBounds) {
    // 测试边界检查
    int arr[5] = {0, 1, 2, 3, 4};
    
    // 有效索引
    EXPECT_NO_THROW(MemoryUtils::check_bounds(arr, 5, 0));
    EXPECT_NO_THROW(MemoryUtils::check_bounds(arr, 5, 4));
    
    // 无效索引
    EXPECT_THROW(MemoryUtils::check_bounds(arr, 5, -1), TinyRendererException);
    EXPECT_THROW(MemoryUtils::check_bounds(arr, 5, 5), TinyRendererException);
}

TEST(MemoryUtilsTest, CheckNullptr) {
    // 测试空指针检查
    int* p = nullptr;
    EXPECT_THROW(MemoryUtils::check_nullptr(p, "Test null pointer"), TinyRendererException);
    
    p = new int;
    EXPECT_NO_THROW(MemoryUtils::check_nullptr(p, "Test valid pointer"));
    delete p;
}

// 测试日志系统
TEST(LoggerTest, LogLevels) {
    // 测试不同级别的日志
    Logger::get_instance().set_log_level(LogLevel::DEBUG);
    
    EXPECT_NO_THROW(Logger::get_instance().debug(ModuleName::APPLICATION, "Debug message"));
    EXPECT_NO_THROW(Logger::get_instance().info(ModuleName::APPLICATION, "Info message"));
    EXPECT_NO_THROW(Logger::get_instance().warn(ModuleName::APPLICATION, "Warn message"));
    EXPECT_NO_THROW(Logger::get_instance().error(ModuleName::APPLICATION, "Error message"));
    EXPECT_NO_THROW(Logger::get_instance().fatal(ModuleName::APPLICATION, "Fatal message"));
}

// 测试命令行解析器
TEST(CommandLineParserTest, ParseArguments) {
    // 测试命令行参数解析
    int argc = 3;
    char* argv[] = {"tinyrenderer", "test.obj", "-o", "output.tga"};
    
    CommandLineParser parser(argc, argv);
    EXPECT_EQ(parser.get_input_files().size(), 1);
    EXPECT_EQ(parser.get_input_files()[0], "test.obj");
    EXPECT_TRUE(parser.has_option("-o"));
    EXPECT_EQ(parser.get_option_value("-o"), "output.tga");
}

// 测试渲染监控
TEST(RenderingMonitorTest, Timeout) {
    // 测试渲染监控超时
    RenderingMonitor monitor(100); // 100毫秒超时
    
    EXPECT_FALSE(monitor.is_timeout());
    
    // 等待150毫秒
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    
    EXPECT_TRUE(monitor.is_timeout());
}

// 测试错误恢复
TEST(ErrorRecoveryTest, RecoverFromError) {
    // 测试错误恢复机制
    ErrorRecovery recovery;
    
    // 记录一个错误
    recovery.record_error(ModuleName::RENDERING, "Test error");
    
    // 尝试恢复
    bool recovered = recovery.attempt_recovery();
    
    // 应该能够恢复
    EXPECT_TRUE(recovered);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
