#include "error_handling.h"
#include <iostream>
#include <fstream>
#include <ctime>
#include <cstring>
#include <algorithm>
#include <stdexcept>

// 日志系统实现
Logger& Logger::getInstance() {
    static Logger instance;
    return instance;
}

Logger::Logger() : currentLevel_(ErrorLevel::INFO) {
    // 初始化日志系统
    log(ErrorLevel::INFO, "Logger", "Logger initialized");
}

Logger::~Logger() {
    // 保存日志到文件
    std::ofstream logFile("tinyrenderer.log", std::ios::app);
    if (logFile.is_open()) {
        for (const auto& line : logBuffer_) {
            logFile << line << std::endl;
        }
        logFile.close();
    }
}

void Logger::setLogLevel(ErrorLevel level) {
    currentLevel_ = level;
    log(ErrorLevel::INFO, "Logger", "Log level set to " + errorLevelToString(level));
}

void Logger::log(ErrorLevel level, const std::string& module, const std::string& message) {
    if (level < currentLevel_) {
        return;
    }
    
    std::string timestamp = getCurrentTimestamp();
    std::string levelStr = errorLevelToString(level);
    std::string logLine = timestamp + " [" + levelStr + "] " + module + ": " + message;
    
    // 输出到控制台
    std::ostream& out = (level >= ErrorLevel::ERROR) ? std::cerr : std::cout;
    out << logLine << std::endl;
    
    // 保存到缓冲区
    logBuffer_.push_back(logLine);
    
    // 如果是致命错误，保存日志并退出
    if (level == ErrorLevel::FATAL) {
        std::ofstream crashReport("crash_report.log");
        if (crashReport.is_open()) {
            crashReport << "TINYRENDERER CRASH REPORT" << std::endl;
            crashReport << "Timestamp: " << timestamp << std::endl;
            crashReport << "Error Level: " << levelStr << std::endl;
            crashReport << "Module: " << module << std::endl;
            crashReport << "Message: " << message << std::endl;
            crashReport << std::endl << "Full Log:" << std::endl;
            for (const auto& line : logBuffer_) {
                crashReport << line << std::endl;
            }
            crashReport.close();
        }
        exit(EXIT_FAILURE);
    }
}

// 工具函数实现
std::string getCurrentTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t_now), "%Y-%m-%d %H:%M:%S") << "." << std::setw(3) << std::setfill('0') << ms.count();
    return ss.str();
}

std::string errorLevelToString(ErrorLevel level) {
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

bool isValidFilePath(const std::string& path) {
    if (path.empty()) {
        return false;
    }
    
    // 检查非法字符
    const std::string illegalChars = "<>:\"/\\|?*";
    return path.find_first_of(illegalChars) == std::string::npos;
}

bool fileExists(const std::string& path) {
    std::ifstream file(path);
    return file.good();
}

bool hasReadPermission(const std::string& path) {
    std::ifstream file(path);
    return file.is_open();
}

bool hasWritePermission(const std::string& path) {
    // 检查目录是否可写
    std::string dir = path;
    size_t pos = dir.find_last_of("/\\");
    if (pos != std::string::npos) {
        dir = dir.substr(0, pos);
    } else {
        dir = ".";
    }
    
    std::ofstream testFile(dir + "/.test_write_permission.tmp");
    if (testFile.is_open()) {
        testFile.close();
        std::remove((dir + "/.test_write_permission.tmp").c_str());
        return true;
    }
    return false;
}

// 内存池实现
MemoryPool& MemoryPool::getInstance() {
    static MemoryPool instance;
    return instance;
}

MemoryPool::MemoryPool() : head_(nullptr), totalAllocated_(0), totalFreed_(0) {
    LOG_INFO("MemoryPool", "MemoryPool initialized");
}

MemoryPool::~MemoryPool() {
    // 释放所有内存块
    Block* current = head_;
    while (current != nullptr) {
        Block* next = current->next;
        ::operator delete(reinterpret_cast<void*>(current));
        current = next;
    }
    LOG_INFO("MemoryPool", "MemoryPool destroyed. Total allocated: " + std::to_string(totalAllocated_) + ", Total freed: " + std::to_string(totalFreed_));
}

void* MemoryPool::allocate(size_t size) {
    // 对齐到8字节
    size = (size + 7) & ~7;
    
    // 查找可用的空闲块
    Block* current = head_;
    Block* prev = nullptr;
    
    while (current != nullptr) {
        if (current->isFree && current->size >= size) {
            // 分裂块
            if (current->size - size >= sizeof(Block) + 8) {
                Block* newBlock = reinterpret_cast<Block*>(reinterpret_cast<char*>(current) + size + sizeof(Block));
                newBlock->size = current->size - size - sizeof(Block);
                newBlock->isFree = true;
                newBlock->next = current->next;
                current->size = size;
                current->next = newBlock;
            }
            current->isFree = false;
            totalAllocated_ += size;
            LOG_DEBUG("MemoryPool", "Allocated " + std::to_string(size) + " bytes");
            return reinterpret_cast<void*>(current + 1);
        }
        prev = current;
        current = current->next;
    }
    
    // 没有可用块，分配新块
    size_t allocSize = std::max(size, DEFAULT_BLOCK_SIZE);
    Block* newBlock = reinterpret_cast<Block*>(::operator new(allocSize + sizeof(Block)));
    if (newBlock == nullptr) {
        THROW_MEMORY_EXCEPTION("Failed to allocate memory", allocSize);
    }
    newBlock->size = allocSize;
    newBlock->isFree = false;
    newBlock->next = nullptr;
    
    if (prev == nullptr) {
        head_ = newBlock;
    } else {
        prev->next = newBlock;
    }
    
    totalAllocated_ += allocSize;
    LOG_DEBUG("MemoryPool", "Allocated new block of " + std::to_string(allocSize) + " bytes");
    return reinterpret_cast<void*>(newBlock + 1);
}

void MemoryPool::deallocate(void* ptr) {
    if (ptr == nullptr) {
        return;
    }
    
    Block* block = reinterpret_cast<Block*>(ptr) - 1;
    block->isFree = true;
    totalFreed_ += block->size;
    LOG_DEBUG("MemoryPool", "Deallocated " + std::to_string(block->size) + " bytes");
    
    // 合并相邻的空闲块
    Block* current = head_;
    while (current != nullptr && current->next != nullptr) {
        if (current->isFree && current->next->isFree) {
            current->size += current->next->size + sizeof(Block);
            current->next = current->next->next;
        } else {
            current = current->next;
        }
    }
}

// 资源管理类实现
ResourceManager& ResourceManager::getInstance() {
    static ResourceManager instance;
    return instance;
}

ResourceManager::ResourceManager() {
    LOG_INFO("ResourceManager", "ResourceManager initialized");
}

ResourceManager::~ResourceManager() {
    releaseAllResources();
    LOG_INFO("ResourceManager", "ResourceManager destroyed");
}

void ResourceManager::registerResource(void* ptr, void(*deleter)(void*)) {
    if (ptr == nullptr || deleter == nullptr) {
        return;
    }
    
    resources_.push_back({ptr, deleter});
    LOG_DEBUG("ResourceManager", "Registered resource at address " + std::to_string(reinterpret_cast<uintptr_t>(ptr)));
}

void ResourceManager::unregisterResource(void* ptr) {
    if (ptr == nullptr) {
        return;
    }
    
    auto it = std::find_if(resources_.begin(), resources_.end(), [ptr](const Resource& res) {
        return res.ptr == ptr;
    });
    
    if (it != resources_.end()) {
        resources_.erase(it);
        LOG_DEBUG("ResourceManager", "Unregistered resource at address " + std::to_string(reinterpret_cast<uintptr_t>(ptr)));
    }
}

void ResourceManager::releaseAllResources() {
    for (const auto& res : resources_) {
        res.deleter(res.ptr);
        LOG_DEBUG("ResourceManager", "Released resource at address " + std::to_string(reinterpret_cast<uintptr_t>(res.ptr)));
    }
    resources_.clear();
}

// 计时器实现
Timer::Timer() : running_(false) {
}

void Timer::start() {
    start_ = std::chrono::high_resolution_clock::now();
    running_ = true;
}

void Timer::stop() {
    end_ = std::chrono::high_resolution_clock::now();
    running_ = false;
}

double Timer::getElapsedSeconds() const {
    if (running_) {
        auto now = std::chrono::high_resolution_clock::now();
        return std::chrono::duration_cast<std::chrono::duration<double>>(now - start_).count();
    } else {
        return std::chrono::duration_cast<std::chrono::duration<double>>(end_ - start_).count();
    }
}

// 渲染监控实现
RenderMonitor& RenderMonitor::getInstance() {
    static RenderMonitor instance;
    return instance;
}

RenderMonitor::RenderMonitor() : timeoutSeconds_(DEFAULT_TIMEOUT) {
    LOG_INFO("RenderMonitor", "RenderMonitor initialized with timeout " + std::to_string(timeoutSeconds_) + " seconds");
}

void RenderMonitor::startRenderTask() {
    timer_.start();
    LOG_DEBUG("RenderMonitor", "Render task started");
}

void RenderMonitor::endRenderTask() {
    timer_.stop();
    LOG_DEBUG("RenderMonitor", "Render task ended. Elapsed time: " + std::to_string(timer_.getElapsedSeconds()) + " seconds");
}

bool RenderMonitor::isRenderTimeout() const {
    if (!timer_.isRunning()) {
        return false;
    }
    return timer_.getElapsedSeconds() > timeoutSeconds_;
}
