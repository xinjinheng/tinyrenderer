#include "error_handling.h"
#include "tgaimage.h"
#include <stdexcept>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <chrono>
#include <thread>
#include <vector>
#include <string>
#include <ctime>
#include <set>
#include <stdexcept>
#include <iostream>

// Logger 单例实例初始化
Logger* Logger::instance = nullptr;

// ErrorInfo 转换为字符串
std::string ErrorInfo::to_string() const {
    std::stringstream ss;
    
    // 格式化时间戳
    std::time_t time = std::chrono::system_clock::to_time_t(timestamp);
    char time_str[26];
    ctime_s(time_str, sizeof(time_str), &time);
    time_str[strlen(time_str) - 1] = ' '; // 移除换行符
    
    // 转换错误等级和模块名称
    std::string level_str, module_str;
    switch (level) {
        case ErrorLevel::DEBUG: level_str = "DEBUG";
        case ErrorLevel::INFO: level_str = "INFO";
        case ErrorLevel::WARN: level_str = "WARN";
        case ErrorLevel::ERROR: level_str = "ERROR";
        case ErrorLevel::FATAL: level_str = "FATAL";
    }
    
    switch (module) {
        case ModuleName::FILE_IO: module_str = "FILE_IO";
        case ModuleName::MEMORY: module_str = "MEMORY";
        case ModuleName::RENDERING: module_str = "RENDERING";
        case ModuleName::MODEL_LOADING: module_str = "MODEL_LOADING";
        case ModuleName::TEXTURE: module_str = "TEXTURE";
        case ModuleName::INPUT_PARAM: module_str = "INPUT_PARAM";
        case ModuleName::CONFIG: module_str = "CONFIG";
        case ModuleName::OTHER: module_str = "OTHER";
    }
    
    ss << time_str << "[" << level_str << "] [" << module_str << "] " << description;
    if (!stack_trace.empty()) {
        ss << "\n堆栈跟踪: " << stack_trace;
    }
    
    return ss.str();
}

// Logger 构造函数
Logger::Logger() : log_level_threshold(ErrorLevel::INFO) {
    // 打开日志文件
    std::string log_filename = "tinyrenderer.log";
    log_file.open(log_filename, std::ios::out | std::ios::app);
    if (!log_file.is_open()) {
        std::cerr << "无法打开日志文件: " << log_filename << std::endl;
    }
}

// Logger 析构函数
Logger::~Logger() {
    if (log_file.is_open()) {
        log_file.close();
    }
}

// 获取 Logger 单例实例
Logger& Logger::get_instance() {
    if (!instance) {
        static std::once_flag flag;
        std::call_once(flag, []() {
            instance = new Logger();
        });
    }
    return *instance;
}

// 设置日志级别阈值
void Logger::set_log_level(ErrorLevel level) {
    log_level_threshold = level;
}

// 获取当前时间字符串
std::string Logger::get_current_time() const {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&time_t_now));
    
    std::stringstream ss;
    ss << buf << "." << std::setw(3) << std::setfill('0') << ms.count();
    return ss.str();
}

// 转换错误等级为字符串
std::string Logger::level_to_string(ErrorLevel level) const {
    switch (level) {
        case ErrorLevel::DEBUG: return "DEBUG";
        case ErrorLevel::INFO: return "INFO";
        case ErrorLevel::WARN: return "WARN";
        case ErrorLevel::ERROR: return "ERROR";
        case ErrorLevel::FATAL: return "FATAL";
        default: return "UNKNOWN";
    }
}

// 转换模块名称为字符串
std::string Logger::module_to_string(ModuleName module) const {
    switch (module) {
        case ModuleName::FILE_IO: return "FILE_IO";
        case ModuleName::MEMORY: return "MEMORY";
        case ModuleName::RENDERING: return "RENDERING";
        case ModuleName::MODEL_LOADING: return "MODEL_LOADING";
        case ModuleName::TEXTURE: return "TEXTURE";
        case ModuleName::INPUT_PARAM: return "INPUT_PARAM";
        case ModuleName::CONFIG: return "CONFIG";
        case ModuleName::OTHER: return "OTHER";
        default: return "UNKNOWN";
    }
}

// 记录日志
void Logger::log(ErrorLevel level, ModuleName module, const std::string& description, 
                 const std::string& stack_trace) {
    if (level < log_level_threshold) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(log_mutex);
    
    ErrorInfo error_info;
    error_info.timestamp = std::chrono::system_clock::now();
    error_info.level = level;
    error_info.module = module;
    error_info.description = description;
    error_info.stack_trace = stack_trace;
    
    std::string log_line = error_info.to_string();
    
    // 输出到控制台
    std::ostream& out = (level >= ErrorLevel::ERROR) ? std::cerr : std::cout;
    out << log_line << std::endl;
    
    // 输出到日志文件
    if (log_file.is_open()) {
        log_file << log_line << std::endl;
        log_file.flush();
    }
}

// 快速日志函数
void Logger::debug(ModuleName module, const std::string& description) {
    log(ErrorLevel::DEBUG, module, description);
}

void Logger::info(ModuleName module, const std::string& description) {
    log(ErrorLevel::INFO, module, description);
}

void Logger::warn(ModuleName module, const std::string& description) {
    log(ErrorLevel::WARN, module, description);
}

void Logger::error(ModuleName module, const std::string& description) {
    log(ErrorLevel::ERROR, module, description);
}

void Logger::fatal(ModuleName module, const std::string& description) {
    log(ErrorLevel::FATAL, module, description);
}

// TinyRendererException 构造函数
TinyRendererException::TinyRendererException(ErrorLevel level, ModuleName module, 
                                             const std::string& description, 
                                             const std::string& stack_trace) {
    error_info.timestamp = std::chrono::system_clock::now();
    error_info.level = level;
    error_info.module = module;
    error_info.description = description;
    error_info.stack_trace = stack_trace;
}

// TinyRendererException what() 函数
const char* TinyRendererException::what() const noexcept {
    static std::string what_str;
    what_str = error_info.to_string();
    return what_str.c_str();
}

// 获取错误信息
const ErrorInfo& TinyRendererException::get_error_info() const {
    return error_info;
}

// FileUtils 函数实现

// 检查文件路径是否合法
bool FileUtils::is_valid_path(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    
    // 检查非法字符
    const std::string illegal_chars = "<>:/\\|?*";
    return path.find_first_of(illegal_chars) == std::string::npos;
}

// 检查文件是否存在
bool FileUtils::file_exists(const std::string& path) {
    std::ifstream file(path);
    return file.good();
}

// 检查文件是否可读
bool FileUtils::is_file_readable(const std::string& path) {
    std::ifstream file(path, std::ios::in);
    return file.is_open();
}

// 检查文件是否可写
bool FileUtils::is_file_writable(const std::string& path) {
    std::ofstream file(path, std::ios::out | std::ios::app);
    return file.is_open();
}

// 读取文件内容，带超时机制
std::vector<char> FileUtils::read_file_with_timeout(const std::string& path, double timeout_seconds) {
    if (!is_valid_path(path)) {
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::FILE_IO, "无效的文件路径: " + path);
    }
    
    if (!file_exists(path)) {
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::FILE_IO, "文件不存在: " + path);
    }
    
    if (!is_file_readable(path)) {
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::FILE_IO, "文件不可读: " + path);
    }
    
    std::vector<char> content;
    std::ifstream file(path, std::ios::binary);
    
    if (!file.is_open()) {
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::FILE_IO, "无法打开文件: " + path);
    }
    
    // 设置超时
    auto start_time = std::chrono::system_clock::now();
    
    // 获取文件大小
    file.seekg(0, std::ios::end);
    std::streampos file_size = file.tellg();
    file.seekg(0, std::ios::beg);
    
    if (file_size > 0) {
        content.resize(static_cast<size_t>(file_size));
        
        // 读取文件内容
        file.read(content.data(), file_size);
        
        if (!file) {
            throw TinyRendererException(ErrorLevel::ERROR, ModuleName::FILE_IO, "文件读取失败: " + path);
        }
    }
    
    auto end_time = std::chrono::system_clock::now();
    auto elapsed_seconds = std::chrono::duration_cast<std::chrono::seconds>(end_time - start_time).count();
    
    if (elapsed_seconds > timeout_seconds) {
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::FILE_IO, "文件读取超时: " + path);
    }
    
    return content;
}

// 获取文件扩展名
std::string FileUtils::get_file_extension(const std::string& path) {
    size_t dot_pos = path.find_last_of('.');
    if (dot_pos == std::string::npos || dot_pos == path.size() - 1) {
        return "";
    }
    
    std::string extension = path.substr(dot_pos + 1);
    std::transform(extension.begin(), extension.end(), extension.begin(), ::tolower);
    return extension;
}

// MemoryUtils 边界检查
void MemoryUtils::check_bounds(size_t index, size_t size, ModuleName module, const std::string& description) {
    if (index >= size) {
        std::stringstream ss;
        ss << description << ": 索引超出范围 (索引: " << index << ", 大小: " << size << ")";
        Logger::get_instance().error(module, ss.str());
        throw TinyRendererException(ErrorLevel::ERROR, module, ss.str());
    }
}

// RenderingMonitor 构造函数
RenderingMonitor::RenderingMonitor(double timeout_seconds) : timeout_seconds(timeout_seconds), is_running(false) {
}

// 开始监控
void RenderingMonitor::start() {
    start_time = std::chrono::system_clock::now();
    is_running = true;
}

// 停止监控
void RenderingMonitor::stop() {
    is_running = false;
}

// 检查是否超时
bool RenderingMonitor::is_timeout() const {
    if (!is_running) {
        return false;
    }
    
    auto current_time = std::chrono::system_clock::now();
    auto elapsed_seconds = std::chrono::duration_cast<std::chrono::seconds>(current_time - start_time).count();
    
    return elapsed_seconds > timeout_seconds;
}

// 获取已运行时间（秒）
double RenderingMonitor::get_elapsed_time() const {
    if (!is_running) {
        return 0.0;
    }
    
    auto current_time = std::chrono::system_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(current_time - start_time).count();
    
    return elapsed / 1000.0;
}

// ErrorRecovery 函数实现

// 创建默认纹理
TGAImage ErrorRecovery::create_default_texture(int width, int height) {
    TGAImage texture(width, height, TGAImage::RGB);
    
    // 创建棋盘格纹理
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            bool is_black = ((x / 8) + (y / 8)) % 2 == 0;
            TGAColor color = is_black ? TGAColor(0, 0, 0, 255) : TGAColor(255, 255, 255, 255);
            texture.set(x, y, color);
        }
    }
    
    return texture;
}

// 处理纹理加载失败
void ErrorRecovery::handle_texture_load_failure(ModuleName module, const std::string& texture_path, 
                                               TGAImage& texture) {
    Logger::get_instance().warn(module, "纹理加载失败，使用默认纹理: " + texture_path);
    texture = create_default_texture(64, 64);
}

// CommandLineParser 构造函数
CommandLineParser::CommandLineParser(int argc, char** argv) : argc(argc), argv(argv) {
}

// 检查参数数量
bool CommandLineParser::check_argument_count(int min_count, int max_count) const {
    if (max_count == -1) {
        max_count = argc - 1;
    }
    
    int actual_count = argc - 1;
    return actual_count >= min_count && actual_count <= max_count;
}

// 获取参数
std::string CommandLineParser::get_argument(int index) const {
    if (index < 0 || index >= argc - 1) {
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::INPUT_PARAM, "参数索引超出范围");
    }
    
    return argv[index + 1];
}

// 检查文件参数是否有效
bool CommandLineParser::is_valid_file_argument(int index, const std::vector<std::string>& supported_extensions) const {
    if (index < 0 || index >= argc - 1) {
        return false;
    }
    
    std::string path = argv[index + 1];
    
    if (!FileUtils::is_valid_path(path)) {
        return false;
    }
    
    if (!FileUtils::file_exists(path)) {
        return false;
    }
    
    if (!FileUtils::is_file_readable(path)) {
        return false;
    }
    
    if (supported_extensions.empty()) {
        return true;
    }
    
    std::string extension = FileUtils::get_file_extension(path);
    return std::find(supported_extensions.begin(), supported_extensions.end(), extension) != supported_extensions.end();
}

// 打印用法说明
void CommandLineParser::print_usage(const std::string& program_name, const std::string& usage_description) const {
    std::cout << "用法: " << program_name << " " << usage_description << std::endl;
}

// ConfigParser 构造函数
ConfigParser::ConfigParser(const std::string& path) : config_path(path) {
}

// 加载配置文件
bool ConfigParser::load_config() {
    // 简单的JSON解析实现（这里只是示例，实际项目中应该使用更完善的JSON库）
    try {
        if (!FileUtils::file_exists(config_path)) {
            Logger::get_instance().warn(ModuleName::CONFIG, "配置文件不存在，使用默认配置: " + config_path);
            return false;
        }
        
        std::vector<char> content = FileUtils::read_file_with_timeout(config_path, 5.0);
        std::string json_str(content.begin(), content.end());
        
        // 这里应该解析JSON并存储配置
        Logger::get_instance().info(ModuleName::CONFIG, "配置文件加载成功: " + config_path);
        return true;
    } catch (const std::exception& e) {
        Logger::get_instance().error(ModuleName::CONFIG, "配置文件解析失败: " + std::string(e.what()));
        return false;
    }
}

// 获取字符串配置
std::string ConfigParser::get_string(const std::string& key, const std::string& default_value) const {
    // 这里应该从解析后的配置中获取值
    return default_value;
}

// 获取整数配置
int ConfigParser::get_int(const std::string& key, int default_value) const {
    // 这里应该从解析后的配置中获取值
    return default_value;
}

// 获取浮点数配置
double ConfigParser::get_double(const std::string& key, double default_value) const {
    // 这里应该从解析后的配置中获取值
    return default_value;
}

// 获取布尔配置
bool ConfigParser::get_bool(const std::string& key, bool default_value) const {
    // 这里应该从解析后的配置中获取值
    return default_value;
}
