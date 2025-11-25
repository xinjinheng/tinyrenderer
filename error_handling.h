#pragma once
#include <string>
#include <stdexcept>
#include <sstream>
#include <chrono>
#include <ctime>
#include <vector>
#include <memory>
#include <mutex>
#include <fstream>
#include <iostream>
#include "tgaimage.h"

// 错误等级枚举
enum class ErrorLevel {
    DEBUG,
    INFO,
    WARN,
    ERROR,
    FATAL
};

// 模块名称枚举
enum class ModuleName {
    FILE_IO,
    MEMORY,
    RENDERING,
    MODEL_LOADING,
    TEXTURE,
    INPUT_PARAM,
    CONFIG,
    OTHER
};

// 错误信息结构体
struct ErrorInfo {
    std::chrono::system_clock::time_point timestamp;
    ErrorLevel level;
    ModuleName module;
    std::string description;
    std::string stack_trace;
    
    // 转换为字符串
    std::string to_string() const;
};

// 日志系统类
class Logger {
private:
    static Logger* instance;
    std::ofstream log_file;
    std::mutex log_mutex;
    ErrorLevel log_level_threshold;
    
    Logger();
    ~Logger();
    
    // 禁止拷贝和移动
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) = delete;
    Logger& operator=(Logger&&) = delete;
    
    // 获取当前时间字符串
    std::string get_current_time() const;
    
    // 转换错误等级为字符串
    std::string level_to_string(ErrorLevel level) const;
    
    // 转换模块名称为字符串
    std::string module_to_string(ModuleName module) const;
    
public:
    // 获取单例实例
    static Logger& get_instance();
    
    // 设置日志级别阈值
    void set_log_level(ErrorLevel level);
    
    // 记录日志
    void log(ErrorLevel level, ModuleName module, const std::string& description, 
             const std::string& stack_trace = "");
    
    // 快速日志函数
    void debug(ModuleName module, const std::string& description);
    void info(ModuleName module, const std::string& description);
    void warn(ModuleName module, const std::string& description);
    void error(ModuleName module, const std::string& description);
    void fatal(ModuleName module, const std::string& description);
};

// 自定义异常类
class TinyRendererException : public std::exception {
private:
    ErrorInfo error_info;
    
public:
    TinyRendererException(ErrorLevel level, ModuleName module, const std::string& description, 
                         const std::string& stack_trace = "");
    
    const char* what() const noexcept override;
    
    const ErrorInfo& get_error_info() const;
};

// 文件操作工具类
class FileUtils {
public:
    // 检查文件路径是否合法
    static bool is_valid_path(const std::string& path);
    
    // 检查文件是否存在
    static bool file_exists(const std::string& path);
    
    // 检查文件是否可读
    static bool is_file_readable(const std::string& path);
    
    // 检查文件是否可写
    static bool is_file_writable(const std::string& path);
    
    // 读取文件内容，带超时机制
    static std::vector<char> read_file_with_timeout(const std::string& path, double timeout_seconds = 30.0);
    
    // 获取文件扩展名
    static std::string get_file_extension(const std::string& path);
};

// 内存管理工具类
class MemoryUtils {
public:
    // 安全内存分配
    template<typename T>
    static T* safe_malloc(size_t size, ModuleName module = ModuleName::MEMORY);
    
    // 安全内存释放
    template<typename T>
    static void safe_free(T* ptr);
    
    // 检查指针是否为空
    template<typename T>
    static void check_nullptr(const T* ptr, ModuleName module, const std::string& description);
    
    // 边界检查
    static void check_bounds(size_t index, size_t size, ModuleName module, const std::string& description);
};

// 渲染监控类
class RenderingMonitor {
private:
    std::chrono::system_clock::time_point start_time;
    double timeout_seconds;
    bool is_running;
    
public:
    RenderingMonitor(double timeout_seconds = 300.0); // 默认5分钟
    
    void start();
    void stop();
    
    // 检查是否超时
    bool is_timeout() const;
    
    // 获取已运行时间（秒）
    double get_elapsed_time() const;
};

// 错误恢复工具类
class ErrorRecovery {
public:
    // 创建默认纹理
    static TGAImage create_default_texture(int width = 64, int height = 64);
    
    // 处理纹理加载失败
    static void handle_texture_load_failure(ModuleName module, const std::string& texture_path, 
                                           TGAImage& texture);
};

// 命令行参数处理类
class CommandLineParser {
private:
    int argc;
    char** argv;
    
public:
    CommandLineParser(int argc, char** argv);
    
    // 检查参数数量
    bool check_argument_count(int min_count, int max_count = -1) const;
    
    // 获取参数
    std::string get_argument(int index) const;
    
    // 检查文件参数是否有效
    bool is_valid_file_argument(int index, const std::vector<std::string>& supported_extensions) const;
    
    // 打印用法说明
    void print_usage(const std::string& program_name, const std::string& usage_description) const;
};

// 配置文件处理类
class ConfigParser {
private:
    std::string config_path;
    
public:
    ConfigParser(const std::string& path);
    
    // 加载配置文件
    bool load_config();
    
    // 获取配置值
    std::string get_string(const std::string& key, const std::string& default_value = "") const;
    int get_int(const std::string& key, int default_value = 0) const;
    double get_double(const std::string& key, double default_value = 0.0) const;
    bool get_bool(const std::string& key, bool default_value = false) const;
};

// 模板函数实现
#include "error_handling.tpp"
