#pragma once
#include <string>
#include <exception>
#include <chrono>
#include <sstream>
#include <iostream>
#include <vector>
#include <memory>

// 错误等级枚举
enum class ErrorLevel {
    DEBUG,
    INFO,
    WARN,
    ERROR,
    FATAL
};

// 错误信息结构体
struct ErrorInfo {
    std::chrono::system_clock::time_point timestamp;
    ErrorLevel level;
    std::string module;
    std::string description;
    std::string stack_trace;
};

// 错误处理类
class ErrorHandler {
private:
    static ErrorHandler* instance;
    std::vector<ErrorInfo> error_log;
    bool enable_debug = false;
    bool enable_log_file = false;
    std::string log_file_path;
    
    ErrorHandler() = default;
    ~ErrorHandler() = default;
    
    // 禁止拷贝和移动
    ErrorHandler(const ErrorHandler&) = delete;
    ErrorHandler& operator=(const ErrorHandler&) = delete;
    ErrorHandler(ErrorHandler&&) = delete;
    ErrorHandler& operator=(ErrorHandler&&) = delete;
    
    // 获取错误等级字符串
    std::string get_level_string(ErrorLevel level) const;
    
    // 生成时间戳字符串
    std::string get_timestamp_string() const;
    
    // 生成堆栈跟踪
    std::string generate_stack_trace() const;
    
    // 写入日志到文件
    void write_log_to_file(const ErrorInfo& error) const;
    
public:
    // 获取单例实例
    static ErrorHandler& get_instance();
    
    // 初始化错误处理
    void init(bool enable_debug = false, bool enable_log_file = false, const std::string& log_file_path = "tinyrenderer.log");
    
    // 记录错误
    void log(ErrorLevel level, const std::string& module, const std::string& description);
    
    // 抛出异常
    [[noreturn]] void throw_exception(const std::string& module, const std::string& description);
    
    // 获取错误日志
    const std::vector<ErrorInfo>& get_error_log() const;
    
    // 清空错误日志
    void clear_error_log();
    
    // 检查是否有致命错误
    bool has_fatal_errors() const;
};

// 文件操作异常处理类
class FileOperationException : public std::exception {
private:
    std::string message;
    
public:
    FileOperationException(const std::string& filename, const std::string& operation, const std::string& reason)
        : message("File operation failed: " + operation + " on " + filename + ": " + reason) {}
    
    const char* what() const noexcept override {
        return message.c_str();
    }
};

// 内存操作异常处理类
class MemoryOperationException : public std::exception {
private:
    std::string message;
    
public:
    MemoryOperationException(const std::string& operation, const std::string& reason)
        : message("Memory operation failed: " + operation + ": " + reason) {}
    
    const char* what() const noexcept override {
        return message.c_str();
    }
};

// 渲染操作异常处理类
class RenderOperationException : public std::exception {
private:
    std::string message;
    
public:
    RenderOperationException(const std::string& operation, const std::string& reason)
        : message("Render operation failed: " + operation + ": " + reason) {}
    
    const char* what() const noexcept override {
        return message.c_str();
    }
};

// 参数异常处理类
class ParameterException : public std::exception {
private:
    std::string message;
    
public:
    ParameterException(const std::string& parameter, const std::string& reason)
        : message("Parameter error: " + parameter + ": " + reason) {}
    
    const char* what() const noexcept override {
        return message.c_str();
    }
};

// 文件操作工具函数
namespace FileUtils {
    // 检查文件是否存在
    bool file_exists(const std::string& filename);
    
    // 检查文件是否可读
    bool file_is_readable(const std::string& filename);
    
    // 检查文件是否可写
    bool file_is_writable(const std::string& filename);
    
    // 检查文件路径是否合法
    bool is_valid_path(const std::string& path);
    
    // 检查文件扩展名是否支持
    bool is_supported_extension(const std::string& filename, const std::vector<std::string>& extensions);
    
    // 获取文件大小
    std::size_t get_file_size(const std::string& filename);
}

// 内存操作工具函数
namespace MemoryUtils {
    // 安全分配内存
    template<typename T>
    T* safe_malloc(std::size_t size, const std::string& module = "MemoryUtils");
    
    // 安全释放内存
    template<typename T>
    void safe_free(T* ptr, const std::string& module = "MemoryUtils");
    
    // 检查指针是否为空
    template<typename T>
    bool is_nullptr(const T* ptr, const std::string& module = "MemoryUtils", const std::string& description = "Null pointer check");
}

// 渲染操作工具函数
namespace RenderUtils {
    // 检查三角形是否退化
    bool is_degenerate_triangle(const vec3& v0, const vec3& v1, const vec3& v2);
    
    // 检查纹理坐标是否合法
    bool is_valid_uv(const vec2& uv);
    
    // 检查法向量是否归一化
    bool is_normalized(const vec3& normal);
    
    // 检查索引是否合法
    bool is_valid_index(int index, int max_index);
    
    // 检查透视除法是否安全
    bool is_safe_for_perspective_divide(const vec4& v);
}

// 模板函数实现
#include "error_handling.tpp"