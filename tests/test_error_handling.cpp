#include <gtest/gtest.h>
#include "error_handling.h"

// 测试ErrorHandler单例模式
TEST(ErrorHandlerTest, SingletonInstance) {
    ErrorHandler& instance1 = ErrorHandler::get_instance();
    ErrorHandler& instance2 = ErrorHandler::get_instance();
    EXPECT_EQ(&instance1, &instance2);
}

// 测试错误等级设置
TEST(ErrorHandlerTest, SetLogLevel) {
    ErrorHandler& handler = ErrorHandler::get_instance();
    handler.set_log_level(ErrorLevel::DEBUG);
    EXPECT_EQ(handler.get_log_level(), ErrorLevel::DEBUG);
    
    handler.set_log_level(ErrorLevel::FATAL);
    EXPECT_EQ(handler.get_log_level(), ErrorLevel::FATAL);
}

// 测试日志文件设置
TEST(ErrorHandlerTest, SetLogFile) {
    ErrorHandler& handler = ErrorHandler::get_instance();
    std::string test_file = "test.log";
    handler.set_log_file(test_file);
    EXPECT_EQ(handler.get_log_file(), test_file);
    
    // 清理测试文件
    if (FileUtils::file_exists(test_file)) {
        std::remove(test_file.c_str());
    }
}

// 测试日志记录
TEST(ErrorHandlerTest, LogMessage) {
    ErrorHandler& handler = ErrorHandler::get_instance();
    std::string test_file = "test.log";
    handler.set_log_file(test_file);
    handler.set_log_level(ErrorLevel::DEBUG);
    
    // 记录不同等级的日志
    handler.log(ErrorLevel::DEBUG, "test", "Debug message");
    handler.log(ErrorLevel::INFO, "test", "Info message");
    handler.log(ErrorLevel::WARN, "test", "Warn message");
    handler.log(ErrorLevel::ERROR, "test", "Error message");
    handler.log(ErrorLevel::FATAL, "test", "Fatal message");
    
    // 检查日志文件是否存在
    EXPECT_TRUE(FileUtils::file_exists(test_file));
    
    // 清理测试文件
    if (FileUtils::file_exists(test_file)) {
        std::remove(test_file.c_str());
    }
}

// 测试异常类
TEST(ExceptionTest, FileOperationException) {
    try {
        throw FileOperationException("test.txt", "File not found");
    } catch (const FileOperationException& e) {
        EXPECT_STREQ(e.what(), "File operation failed on test.txt: File not found");
        EXPECT_STREQ(e.get_filename().c_str(), "test.txt");
    }
}

TEST(ExceptionTest, MemoryAllocationException) {
    try {
        throw MemoryAllocationException(1024);
    } catch (const MemoryAllocationException& e) {
        EXPECT_STREQ(e.what(), "Failed to allocate 1024 bytes");
        EXPECT_EQ(e.get_size(), 1024);
    }
}

TEST(ExceptionTest, RenderException) {
    try {
        throw RenderException("Triangle rasterization failed");
    } catch (const RenderException& e) {
        EXPECT_STREQ(e.what(), "Rendering failed: Triangle rasterization failed");
    }
}

TEST(ExceptionTest, ParameterException) {
    try {
        throw ParameterException("width", "Width must be positive");
    } catch (const ParameterException& e) {
        EXPECT_STREQ(e.what(), "Invalid parameter 'width': Width must be positive");
        EXPECT_STREQ(e.get_parameter_name().c_str(), "width");
    }
}

TEST(ExceptionTest, RenderTimeoutException) {
    try {
        throw RenderTimeoutException("Rendering timed out after 300 seconds");
    } catch (const RenderTimeoutException& e) {
        EXPECT_STREQ(e.what(), "Rendering timed out: Rendering timed out after 300 seconds");
    }
}

// 测试文件工具函数
TEST(FileUtilsTest, IsValidFilePath) {
    EXPECT_TRUE(FileUtils::is_valid_file_path("test.txt"));
    EXPECT_TRUE(FileUtils::is_valid_file_path("/path/to/test.txt"));
    EXPECT_TRUE(FileUtils::is_valid_file_path("C:\\path\\to\\test.txt"));
    
    // 包含非法字符的路径
    EXPECT_FALSE(FileUtils::is_valid_file_path("test<file.txt"));
    EXPECT_FALSE(FileUtils::is_valid_file_path("test>file.txt"));
    EXPECT_FALSE(FileUtils::is_valid_file_path("test:file.txt"));
    EXPECT_FALSE(FileUtils::is_valid_file_path("test""file.txt"));
    EXPECT_FALSE(FileUtils::is_valid_file_path("test|file.txt"));
    EXPECT_FALSE(FileUtils::is_valid_file_path("test?file.txt"));
    EXPECT_FALSE(FileUtils::is_valid_file_path("test*file.txt"));
}

TEST(FileUtilsTest, IsFileExtensionSupported) {
    EXPECT_TRUE(FileUtils::is_file_extension_supported("test.txt", {"txt", "doc"}));
    EXPECT_TRUE(FileUtils::is_file_extension_supported("test.obj", {"obj"}));
    EXPECT_FALSE(FileUtils::is_file_extension_supported("test.txt", {"obj", "tga"}));
    EXPECT_FALSE(FileUtils::is_file_extension_supported("test", {"txt"}));
}

TEST(FileUtilsTest, FileExists) {
    // 创建临时文件
    std::string temp_file = "temp_test.txt";
    std::ofstream ofs(temp_file);
    ofs << "test";
    ofs.close();
    
    EXPECT_TRUE(FileUtils::file_exists(temp_file));
    EXPECT_FALSE(FileUtils::file_exists("non_existent_file.txt"));
    
    // 清理临时文件
    std::remove(temp_file.c_str());
}

TEST(FileUtilsTest, HasReadPermission) {
    // 创建临时文件
    std::string temp_file = "temp_test.txt";
    std::ofstream ofs(temp_file);
    ofs << "test";
    ofs.close();
    
    EXPECT_TRUE(FileUtils::has_read_permission(temp_file));
    EXPECT_FALSE(FileUtils::has_read_permission("non_existent_file.txt"));
    
    // 清理临时文件
    std::remove(temp_file.c_str());
}

TEST(FileUtilsTest, HasWritePermission) {
    // 创建临时文件
    std::string temp_file = "temp_test.txt";
    std::ofstream ofs(temp_file);
    ofs << "test";
    ofs.close();
    
    EXPECT_TRUE(FileUtils::has_write_permission(temp_file));
    EXPECT_FALSE(FileUtils::has_write_permission("non_existent_directory/non_existent_file.txt"));
    
    // 清理临时文件
    std::remove(temp_file.c_str());
}

TEST(FileUtilsTest, GetFileSize) {
    // 创建临时文件
    std::string temp_file = "temp_test.txt";
    std::ofstream ofs(temp_file);
    ofs << "test";
    ofs.close();
    
    EXPECT_EQ(FileUtils::get_file_size(temp_file), 4);
    EXPECT_EQ(FileUtils::get_file_size("non_existent_file.txt"), -1);
    
    // 清理临时文件
    std::remove(temp_file.c_str());
}

// 测试内存工具函数
TEST(MemoryUtilsTest, SafeMalloc) {
    void* ptr = MemoryUtils::safe_malloc(1024);
    EXPECT_NE(ptr, nullptr);
    MemoryUtils::safe_free(ptr);
    
    // 测试释放空指针
    MemoryUtils::safe_free(nullptr);
}

TEST(MemoryUtilsTest, IsNullptr) {
    void* ptr = nullptr;
    EXPECT_TRUE(MemoryUtils::is_nullptr(ptr));
    
    ptr = MemoryUtils::safe_malloc(1024);
    EXPECT_FALSE(MemoryUtils::is_nullptr(ptr));
    MemoryUtils::safe_free(ptr);
}

// 测试渲染工具函数
TEST(RenderUtilsTest, IsValidMatrix) {
    mat<4,4> valid_mat = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    EXPECT_TRUE(RenderUtils::is_valid_matrix(valid_mat));
    
    mat<4,4> invalid_mat;
    invalid_mat[0][0] = std::nan("0");
    EXPECT_FALSE(RenderUtils::is_valid_matrix(invalid_mat));
    
    invalid_mat[0][0] = std::inf("0");
    EXPECT_FALSE(RenderUtils::is_valid_matrix(invalid_mat));
}

TEST(RenderUtilsTest, IsValidVector) {
    vec3 valid_vec = {1, 2, 3};
    EXPECT_TRUE(RenderUtils::is_valid_vector(valid_vec));
    
    vec3 invalid_vec;
    invalid_vec[0] = std::nan("0");
    EXPECT_FALSE(RenderUtils::is_valid_vector(invalid_vec));
    
    invalid_vec[0] = std::inf("0");
    EXPECT_FALSE(RenderUtils::is_valid_vector(invalid_vec));
}

TEST(RenderUtilsTest, IsValidUVCoordinate) {
    vec2 valid_uv = {0.5, 0.5};
    EXPECT_TRUE(RenderUtils::is_valid_uv_coordinate(valid_uv));
    
    vec2 invalid_uv1 = {-0.1, 0.5};
    EXPECT_FALSE(RenderUtils::is_valid_uv_coordinate(invalid_uv1));
    
    vec2 invalid_uv2 = {1.1, 0.5};
    EXPECT_FALSE(RenderUtils::is_valid_uv_coordinate(invalid_uv2));
    
    vec2 invalid_uv3 = {0.5, -0.1};
    EXPECT_FALSE(RenderUtils::is_valid_uv_coordinate(invalid_uv3));
    
    vec2 invalid_uv4 = {0.5, 1.1};
    EXPECT_FALSE(RenderUtils::is_valid_uv_coordinate(invalid_uv4));
}

TEST(RenderUtilsTest, IsNormalized) {
    vec3 normalized_vec = {1, 0, 0};
    EXPECT_TRUE(RenderUtils::is_normalized(normalized_vec));
    
    vec3 non_normalized_vec = {2, 0, 0};
    EXPECT_FALSE(RenderUtils::is_normalized(non_normalized_vec));
    
    vec3 almost_normalized_vec = {0.9999999999, 0, 0};
    EXPECT_TRUE(RenderUtils::is_normalized(almost_normalized_vec));
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
