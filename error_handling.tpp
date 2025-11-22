#pragma once
#include "error_handling.h"

// 安全分配内存
template<typename T>
T* MemoryUtils::safe_malloc(std::size_t size, const std::string& module) {
    if (size == 0) {
        ErrorHandler::get_instance().log(ErrorLevel::WARN, module, "Attempt to allocate zero-sized memory");
        return nullptr;
    }
    
    T* ptr = static_cast<T*>(malloc(size * sizeof(T)));
    if (!ptr) {
        std::stringstream ss;
        ss << "Failed to allocate " << size * sizeof(T) << " bytes of memory";
        ErrorHandler::get_instance().log(ErrorLevel::ERROR, module, ss.str());
        throw MemoryOperationException("malloc", ss.str());
    }
    
    ErrorHandler::get_instance().log(ErrorLevel::DEBUG, module, "Memory allocation successful");
    return ptr;
}

// 安全释放内存
template<typename T>
void MemoryUtils::safe_free(T* ptr, const std::string& module) {
    if (ptr) {
        free(ptr);
        ErrorHandler::get_instance().log(ErrorLevel::DEBUG, module, "Memory deallocation successful");
    }
}

// 检查指针是否为空
template<typename T>
bool MemoryUtils::is_nullptr(const T* ptr, const std::string& module, const std::string& description) {
    if (!ptr) {
        ErrorHandler::get_instance().log(ErrorLevel::ERROR, module, "Null pointer detected: " + description);
        return true;
    }
    return false;
}