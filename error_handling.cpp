#include "error_handling.h"
#include <fstream>
#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <execinfo.h>

// 初始化单例实例
ErrorHandler* ErrorHandler::instance = nullptr;

// 获取单例实例
ErrorHandler& ErrorHandler::get_instance() {
    if (!instance) {
        instance = new ErrorHandler();
    }
    return *instance;
}

// 获取错误等级字符串
std::string ErrorHandler::get_level_string(ErrorLevel level) const {
    switch (level) {
        case ErrorLevel::DEBUG:
            return "DEBUG";
        case ErrorLevel::INFO:
            return "INFO";
        case ErrorLevel::WARN:
            return "WARN";
        case ErrorLevel::ERROR:
            return "ERROR";
        case ErrorLevel::FATAL:
            return "FATAL";
        default:
            return "UNKNOWN";
    }
}

// 生成时间戳字符串
std::string ErrorHandler::get_timestamp_string() const {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto tm = *std::localtime(&time_t);
    
    std::stringstream ss;
    ss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

// 生成堆栈跟踪
std::string ErrorHandler::generate_stack_trace() const {
    const int max_frames = 10;
    void* frames[max_frames];
    int num_frames = backtrace(frames, max_frames);
    char** symbols = backtrace_symbols(frames, num_frames);
    
    std::stringstream ss;
    for (int i = 1; i < num_frames; ++i) { // 跳过当前函数
        ss << symbols[i] << std::endl;
    }
    
    free(symbols);
    return ss.str();
}

// 写入日志到文件
void ErrorHandler::write_log_to_file(const ErrorInfo& error) const {
    if (!enable_log_file) {
        return;
    }
    
    std::ofstream log_file(log_file_path, std::ios::app);
    if (!log_file.is_open()) {
        std::cerr << "Failed to open log file: " << log_file_path << std::endl;
        return;
    }
    
    log_file << "[" << get_timestamp_string() << "] "
             << get_level_string(error.level) << " "
             << error.module << ": "
             << error.description << std::endl;
    
    if (!error.stack_trace.empty()) {
        log_file << "Stack trace:\n" << error.stack_trace << std::endl;
    }
    
    log_file.close();
}

// 初始化错误处理
void ErrorHandler::init(bool enable_debug, bool enable_log_file, const std::string& log_file_path) {
    this->enable_debug = enable_debug;
    this->enable_log_file = enable_log_file;
    this->log_file_path = log_file_path;
    
    // 写入初始化信息
    log(ErrorLevel::INFO, "ErrorHandler", "Error handling initialized");
}

// 记录错误
void ErrorHandler::log(ErrorLevel level, const std::string& module, const std::string& description) {
    // 过滤掉DEBUG级别的日志，除非启用了DEBUG模式
    if (level == ErrorLevel::DEBUG && !enable_debug) {
        return;
    }
    
    ErrorInfo error;
    error.timestamp = std::chrono::system_clock::now();
    error.level = level;
    error.module = module;
    error.description = description;
    
    // 只有ERROR和FATAL级别的错误才生成堆栈跟踪
    if (level == ErrorLevel::ERROR || level == ErrorLevel::FATAL) {
        error.stack_trace = generate_stack_trace();
    }
    
    // 添加到错误日志
    error_log.push_back(error);
    
    // 写入日志到文件
    write_log_to_file(error);
    
    // 在控制台输出错误信息
    std::cerr << "[" << get_timestamp_string() << "] "
              << get_level_string(level) << " "
              << module << ": "
              << description << std::endl;
    
    // 如果是FATAL级别的错误，退出程序
    if (level == ErrorLevel::FATAL) {
        std::cerr << "Fatal error occurred, exiting program..." << std::endl;
        exit(EXIT_FAILURE);
    }
}

// 抛出异常
[[noreturn]] void ErrorHandler::throw_exception(const std::string& module, const std::string& description) {
    log(ErrorLevel::ERROR, module, description);
    throw std::runtime_error(description);
}

// 获取错误日志
const std::vector<ErrorInfo>& ErrorHandler::get_error_log() const {
    return error_log;
}

// 清空错误日志
void ErrorHandler::clear_error_log() {
    error_log.clear();
}

// 检查是否有致命错误
bool ErrorHandler::has_fatal_errors() const {
    return std::any_of(error_log.begin(), error_log.end(),
        [](const ErrorInfo& error) { return error.level == ErrorLevel::FATAL; });
}

// 检查文件是否存在
bool FileUtils::file_exists(const std::string& filename) {
    struct stat buffer;
    return (stat(filename.c_str(), &buffer) == 0);
}

// 检查文件是否可读
bool FileUtils::file_is_readable(const std::string& filename) {
    return (access(filename.c_str(), R_OK) == 0);
}

// 检查文件是否可写
bool FileUtils::file_is_writable(const std::string& filename) {
    return (access(filename.c_str(), W_OK) == 0);
}

// 检查文件路径是否合法
bool FileUtils::is_valid_path(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    
    // 检查是否包含非法字符
    const std::string illegal_chars = ":*?\"<>|";
    if (path.find_first_of(illegal_chars) != std::string::npos) {
        return false;
    }
    
    // 检查路径长度是否超过限制
    if (path.length() > PATH_MAX) {
        return false;
    }
    
    return true;
}

// 检查文件扩展名是否支持
bool FileUtils::is_supported_extension(const std::string& filename, const std::vector<std::string>& extensions) {
    size_t dot_pos = filename.find_last_of('.');
    if (dot_pos == std::string::npos) {
        return false;
    }
    
    std::string extension = filename.substr(dot_pos + 1);
    std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
    
    return std::find(extensions.begin(), extensions.end(), extension) != extensions.end();
}

// 获取文件大小
std::size_t FileUtils::get_file_size(const std::string& filename) {
    struct stat buffer;
    if (stat(filename.c_str(), &buffer) != 0) {
        return 0;
    }
    return buffer.st_size;
}

// 检查三角形是否退化
bool RenderUtils::is_degenerate_triangle(const vec3& v0, const vec3& v1, const vec3& v2) {
    vec3 edge1 = v1 - v0;
    vec3 edge2 = v2 - v0;
    vec3 cross_product = cross(edge1, edge2);
    return (norm(cross_product) < 1e-9);
}

// 检查纹理坐标是否合法
bool RenderUtils::is_valid_uv(const vec2& uv) {
    return (uv.x >= 0.0 && uv.x <= 1.0 && uv.y >= 0.0 && uv.y <= 1.0);
}

// 检查法向量是否归一化
bool RenderUtils::is_normalized(const vec3& normal) {
    double length = norm(normal);
    return (std::abs(length - 1.0) < 1e-6);
}

// 检查索引是否合法
bool RenderUtils::is_valid_index(int index, int max_index) {
    return (index >= 0 && index < max_index);
}

// 检查透视除法是否安全
bool RenderUtils::is_safe_for_perspective_divide(const vec4& v) {
    return (std::abs(v.w) > 1e-9);
}