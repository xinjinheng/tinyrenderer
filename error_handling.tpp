#include "error_handling.h"

// MemoryUtils 模板函数实现

template<typename T>
T* MemoryUtils::safe_malloc(size_t size, ModuleName module) {
    T* ptr = static_cast<T*>(malloc(size * sizeof(T)));
    if (!ptr) {
        std::stringstream ss;
        ss << "内存分配失败，大小: " << size * sizeof(T) << " 字节";
        Logger::get_instance().fatal(module, ss.str());
        throw TinyRendererException(ErrorLevel::FATAL, module, ss.str());
    }
    return ptr;
}

template<typename T>
void MemoryUtils::safe_free(T* ptr) {
    if (ptr) {
        free(ptr);
    }
}

template<typename T>
void MemoryUtils::check_nullptr(const T* ptr, ModuleName module, const std::string& description) {
    if (!ptr) {
        Logger::get_instance().error(module, description);
        throw TinyRendererException(ErrorLevel::ERROR, module, description);
    }
}
