#pragma once
#include <string>
#include <stdexcept>
#include <sstream>
#include <chrono>
#include <vector>

// 错误等级枚举
enum class ErrorLevel {
    DEBUG,
    INFO,
    WARN,
    ERROR,
    FATAL
};

// 自定义异常类
class TinyRendererException : public std::runtime_error {
public:
    TinyRendererException(const std::string& message, ErrorLevel level = ErrorLevel::ERROR)
        : std::runtime_error(message), level_(level) {}
    
    ErrorLevel getLevel() const { return level_; }
    
private:
    ErrorLevel level_;
};

// 文件操作相关异常
class FileException : public TinyRendererException {
public:
    FileException(const std::string& message, const std::string& filename)
        : TinyRendererException(message, ErrorLevel::ERROR), filename_(filename) {}
    
    const std::string& getFilename() const { return filename_; }
    
private:
    std::string filename_;
};

// 内存相关异常
class MemoryException : public TinyRendererException {
public:
    MemoryException(const std::string& message, size_t size = 0)
        : TinyRendererException(message, ErrorLevel::FATAL), size_(size) {}
    
    size_t getSize() const { return size_; }
    
private:
    size_t size_;
};

// 渲染相关异常
class RenderException : public TinyRendererException {
public:
    RenderException(const std::string& message)
        : TinyRendererException(message, ErrorLevel::ERROR) {}
};

// 参数相关异常
class ParameterException : public TinyRendererException {
public:
    ParameterException(const std::string& message)
        : TinyRendererException(message, ErrorLevel::WARN) {}
};

// 日志系统类
class Logger {
public:
    static Logger& getInstance();
    
    void setLogLevel(ErrorLevel level);
    void log(ErrorLevel level, const std::string& module, const std::string& message);
    
    // 便捷方法
    void debug(const std::string& module, const std::string& message) { log(ErrorLevel::DEBUG, module, message); }
    void info(const std::string& module, const std::string& message) { log(ErrorLevel::INFO, module, message); }
    void warn(const std::string& module, const std::string& message) { log(ErrorLevel::WARN, module, message); }
    void error(const std::string& module, const std::string& message) { log(ErrorLevel::ERROR, module, message); }
    void fatal(const std::string& module, const std::string& message) { log(ErrorLevel::FATAL, module, message); }
    
private:
    Logger();
    ~Logger();
    
    ErrorLevel currentLevel_;
    std::vector<std::string> logBuffer_;
};

// 工具函数
std::string getCurrentTimestamp();
std::string errorLevelToString(ErrorLevel level);
bool isValidFilePath(const std::string& path);
bool fileExists(const std::string& path);
bool hasReadPermission(const std::string& path);
bool hasWritePermission(const std::string& path);

// 内存池类
class MemoryPool {
public:
    static MemoryPool& getInstance();
    
    void* allocate(size_t size);
    void deallocate(void* ptr);
    
    size_t getTotalAllocated() const { return totalAllocated_; }
    size_t getTotalFreed() const { return totalFreed_; }
    
private:
    MemoryPool();
    ~MemoryPool();
    
    struct Block {
        size_t size;
        bool isFree;
        Block* next;
    };
    
    Block* head_;
    size_t totalAllocated_;
    size_t totalFreed_;
    const size_t DEFAULT_BLOCK_SIZE = 4096;
};

// 资源管理类
class ResourceManager {
public:
    static ResourceManager& getInstance();
    
    void registerResource(void* ptr, void(*deleter)(void*));
    void unregisterResource(void* ptr);
    void releaseAllResources();
    
private:
    ResourceManager();
    ~ResourceManager();
    
    struct Resource {
        void* ptr;
        void(*deleter)(void*);
    };
    
    std::vector<Resource> resources_;
};

// 计时器类
class Timer {
public:
    Timer();
    
    void start();
    void stop();
    double getElapsedSeconds() const;
    bool isRunning() const { return running_; }
    
private:
    std::chrono::high_resolution_clock::time_point start_;
    std::chrono::high_resolution_clock::time_point end_;
    bool running_;
};

// 渲染监控类
class RenderMonitor {
public:
    static RenderMonitor& getInstance();
    
    void startRenderTask();
    void endRenderTask();
    bool isRenderTimeout() const;
    
    void setTimeout(double seconds) { timeoutSeconds_ = seconds; }
    double getTimeout() const { return timeoutSeconds_; }
    
private:
    RenderMonitor();
    
    Timer timer_;
    double timeoutSeconds_;
    const double DEFAULT_TIMEOUT = 300.0; // 5分钟
};

// 宏定义
#define LOG_DEBUG(module, message) Logger::getInstance().debug(module, message)
#define LOG_INFO(module, message) Logger::getInstance().info(module, message)
#define LOG_WARN(module, message) Logger::getInstance().warn(module, message)
#define LOG_ERROR(module, message) Logger::getInstance().error(module, message)
#define LOG_FATAL(module, message) Logger::getInstance().fatal(module, message)

#define THROW_FILE_EXCEPTION(message, filename) throw FileException(message, filename)
#define THROW_MEMORY_EXCEPTION(message, size) throw MemoryException(message, size)
#define THROW_RENDER_EXCEPTION(message) throw RenderException(message)
#define THROW_PARAMETER_EXCEPTION(message) throw ParameterException(message)

#define SAFE_DELETE(ptr) do { if (ptr) { delete ptr; ptr = nullptr; } } while(0)
#define SAFE_DELETE_ARRAY(ptr) do { if (ptr) { delete[] ptr; ptr = nullptr; } } while(0)

#define ALLOCATE(size) MemoryPool::getInstance().allocate(size)
#define DEALLOCATE(ptr) MemoryPool::getInstance().deallocate(ptr)
