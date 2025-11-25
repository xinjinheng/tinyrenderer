#include <iostream>
#include <cstring>
#include <stdexcept>
#include "tgaimage.h"
#include "error_handling.h"

TGAImage::TGAImage(const int w, const int h, const int bpp, TGAColor c) : w(w), h(h), bpp(bpp), data(w*h*bpp, 0) {
    for (int j=0; j<h; j++)
        for (int i=0; i<w; i++)
            set(i, j, c);
}

bool TGAImage::read_tga_file(const std::string filename) {
    try {
        // 检查文件路径合法性
        if (!FileUtils::is_valid_path(filename)) {
            Logger::get_instance().error(ModuleName::TEXTURE, "无效的TGA文件路径: " + filename);
            return false;
        }
        
        // 检查文件是否存在
        if (!FileUtils::file_exists(filename)) {
            Logger::get_instance().error(ModuleName::TEXTURE, "TGA文件不存在: " + filename);
            return false;
        }
        
        // 检查文件是否可读
        if (!FileUtils::is_file_readable(filename)) {
            Logger::get_instance().error(ModuleName::TEXTURE, "TGA文件不可读: " + filename);
            return false;
        }
        
        std::ifstream in;
        in.open(filename, std::ios::binary);
        if (!in.is_open()) {
            Logger::get_instance().error(ModuleName::TEXTURE, "无法打开TGA文件: " + filename);
            return false;
        }
        
        // 设置超时
        auto start_time = std::chrono::system_clock::now();
        
        TGAHeader header;
        in.read(reinterpret_cast<char *>(&header), sizeof(header));
        if (!in.good()) {
            Logger::get_instance().error(ModuleName::TEXTURE, "读取TGA文件头失败: " + filename);
            return false;
        }
        
        w   = header.width;
        h   = header.height;
        bpp = header.bitsperpixel >> 3;
        
        if (w <= 0 || h <= 0) {
            Logger::get_instance().error(ModuleName::TEXTURE, "无效的TGA图像尺寸: " + std::to_string(w) + "x" + std::to_string(h));
            return false;
        }
        
        if (bpp != GRAYSCALE && bpp != RGB && bpp != RGBA) {
            Logger::get_instance().error(ModuleName::TEXTURE, "不支持的TGA像素格式: " + std::to_string(bpp * 8) + "位");
            return false;
        }
        
        size_t nbytes = bpp * w * h;
        data = std::vector<std::uint8_t>(nbytes, 0);
        
        if (3 == header.datatypecode || 2 == header.datatypecode) {
            in.read(reinterpret_cast<char *>(data.data()), nbytes);
            if (!in.good()) {
                Logger::get_instance().error(ModuleName::TEXTURE, "读取TGA图像数据失败: " + filename);
                return false;
            }
        } else if (10 == header.datatypecode || 11 == header.datatypecode) {
            if (!load_rle_data(in)) {
                Logger::get_instance().error(ModuleName::TEXTURE, "读取RLE压缩的TGA图像数据失败: " + filename);
                return false;
            }
        } else {
            Logger::get_instance().error(ModuleName::TEXTURE, "未知的TGA文件格式: " + std::to_string((int)header.datatypecode));
            return false;
        }
        
        // 检查超时
        auto end_time = std::chrono::system_clock::now();
        auto elapsed_seconds = std::chrono::duration_cast<std::chrono::seconds>(end_time - start_time).count();
        if (elapsed_seconds > 30.0) {
            Logger::get_instance().error(ModuleName::TEXTURE, "TGA文件读取超时: " + filename);
            return false;
        }
        
        if (!(header.imagedescriptor & 0x20))
            flip_vertically();
        if (header.imagedescriptor & 0x10)
            flip_horizontally();
        
        Logger::get_instance().info(ModuleName::TEXTURE, "TGA文件读取成功: " + filename + ", 尺寸: " + std::to_string(w) + "x" + std::to_string(h) + ", 格式: " + std::to_string(bpp * 8) + "位");
        return true;
        
    } catch (const std::exception& e) {
        Logger::get_instance().error(ModuleName::TEXTURE, "TGA文件读取异常: " + filename + ", 错误: " + std::string(e.what()));
        return false;
    }
}

bool TGAImage::load_rle_data(std::ifstream &in) {
    try {
        size_t pixelcount = w * h;
        size_t currentpixel = 0;
        size_t currentbyte  = 0;
        TGAColor colorbuffer;
        
        do {
            std::uint8_t chunkheader = 0;
            chunkheader = in.get();
            if (!in.good()) {
                Logger::get_instance().error(ModuleName::TEXTURE, "读取RLE块头失败");
                return false;
            }
            
            if (chunkheader < 128) {
                chunkheader++;
                for (int i = 0; i < chunkheader; i++) {
                    in.read(reinterpret_cast<char *>(colorbuffer.bgra), bpp);
                    if (!in.good()) {
                        Logger::get_instance().error(ModuleName::TEXTURE, "读取RLE原始像素数据失败");
                        return false;
                    }
                    for (int t = 0; t < bpp; t++)
                        data[currentbyte++] = colorbuffer.bgra[t];
                    currentpixel++;
                    if (currentpixel > pixelcount) {
                        Logger::get_instance().error(ModuleName::TEXTURE, "RLE数据读取超出预期像素数");
                        return false;
                    }
                }
            } else {
                chunkheader -= 127;
                in.read(reinterpret_cast<char *>(colorbuffer.bgra), bpp);
                if (!in.good()) {
                    Logger::get_instance().error(ModuleName::TEXTURE, "读取RLE重复像素数据失败");
                    return false;
                }
                for (int i = 0; i < chunkheader; i++) {
                    for (int t = 0; t < bpp; t++)
                        data[currentbyte++] = colorbuffer.bgra[t];
                    currentpixel++;
                    if (currentpixel > pixelcount) {
                        Logger::get_instance().error(ModuleName::TEXTURE, "RLE数据读取超出预期像素数");
                        return false;
                    }
                }
            }
        } while (currentpixel < pixelcount);
        
        return true;
        
    } catch (const std::exception& e) {
        Logger::get_instance().error(ModuleName::TEXTURE, "RLE数据加载异常: " + std::string(e.what()));
        return false;
    }
}

bool TGAImage::write_tga_file(const std::string filename, const bool vflip, const bool rle) const {
    try {
        // 检查文件路径合法性
        if (!FileUtils::is_valid_path(filename)) {
            Logger::get_instance().error(ModuleName::FILE_IO, "无效的TGA文件路径: " + filename);
            return false;
        }
        
        // 检查文件是否可写
        if (!FileUtils::is_file_writable(filename)) {
            Logger::get_instance().error(ModuleName::FILE_IO, "TGA文件不可写: " + filename);
            return false;
        }
        
        constexpr std::uint8_t developer_area_ref[4] = {0, 0, 0, 0};
        constexpr std::uint8_t extension_area_ref[4] = {0, 0, 0, 0};
        constexpr std::uint8_t footer[18] = {'T','R','U','E','V','I','S','I','O','N','-','X','F','I','L','E','.','\0'};
        
        std::ofstream out;
        out.open(filename, std::ios::binary);
        if (!out.is_open()) {
            Logger::get_instance().error(ModuleName::FILE_IO, "无法打开TGA文件进行写入: " + filename);
            return false;
        }
        
        TGAHeader header = {};
        header.bitsperpixel = bpp << 3;
        header.width  = w;
        header.height = h;
        header.datatypecode = (bpp == GRAYSCALE ? (rle ? 11 : 3) : (rle ? 10 : 2));
        header.imagedescriptor = vflip ? 0x00 : 0x20; // top-left or bottom-left origin
        
        out.write(reinterpret_cast<const char *>(&header), sizeof(header));
        if (!out.good()) {
            Logger::get_instance().error(ModuleName::FILE_IO, "写入TGA文件头失败: " + filename);
            return false;
        }
        
        if (!rle) {
            out.write(reinterpret_cast<const char *>(data.data()), w * h * bpp);
            if (!out.good()) {
                Logger::get_instance().error(ModuleName::FILE_IO, "写入TGA图像数据失败: " + filename);
                return false;
            }
        } else if (!unload_rle_data(out)) {
            Logger::get_instance().error(ModuleName::FILE_IO, "写入RLE压缩的TGA图像数据失败: " + filename);
            return false;
        }
        
        out.write(reinterpret_cast<const char *>(developer_area_ref), sizeof(developer_area_ref));
        if (!out.good()) {
            Logger::get_instance().error(ModuleName::FILE_IO, "写入TGA开发者区域失败: " + filename);
            return false;
        }
        
        out.write(reinterpret_cast<const char *>(extension_area_ref), sizeof(extension_area_ref));
        if (!out.good()) {
            Logger::get_instance().error(ModuleName::FILE_IO, "写入TGA扩展区域失败: " + filename);
            return false;
        }
        
        out.write(reinterpret_cast<const char *>(footer), sizeof(footer));
        if (!out.good()) {
            Logger::get_instance().error(ModuleName::FILE_IO, "写入TGA文件尾失败: " + filename);
            return false;
        }
        
        Logger::get_instance().info(ModuleName::FILE_IO, "TGA文件写入成功: " + filename + ", 尺寸: " + std::to_string(w) + "x" + std::to_string(h) + ", 格式: " + std::to_string(bpp * 8) + "位");
        return true;
        
    } catch (const std::exception& e) {
        Logger::get_instance().error(ModuleName::FILE_IO, "TGA文件写入异常: " + filename + ", 错误: " + std::string(e.what()));
        return false;
    }
}

bool TGAImage::unload_rle_data(std::ofstream &out) const {
    try {
        const std::uint8_t max_chunk_length = 128;
        size_t npixels = w * h;
        size_t curpix = 0;
        
        while (curpix < npixels) {
            size_t chunkstart = curpix * bpp;
            size_t curbyte = curpix * bpp;
            std::uint8_t run_length = 1;
            bool raw = true;
            
            while (curpix + run_length < npixels && run_length < max_chunk_length) {
                bool succ_eq = true;
                for (int t = 0; succ_eq && t < bpp; t++)
                    succ_eq = (data[curbyte + t] == data[curbyte + t + bpp]);
                curbyte += bpp;
                
                if (1 == run_length)
                    raw = !succ_eq;
                
                if (raw && succ_eq) {
                    run_length--;
                    break;
                }
                
                if (!raw && !succ_eq)
                    break;
                
                run_length++;
            }
            
            curpix += run_length;
            out.put(raw ? run_length - 1 : run_length + 127);
            if (!out.good()) {
                Logger::get_instance().error(ModuleName::FILE_IO, "写入RLE块头失败");
                return false;
            }
            
            out.write(reinterpret_cast<const char *>(data.data() + chunkstart), (raw ? run_length * bpp : bpp));
            if (!out.good()) {
                Logger::get_instance().error(ModuleName::FILE_IO, "写入RLE块数据失败");
                return false;
            }
        }
        
        return true;
        
    } catch (const std::exception& e) {
        Logger::get_instance().error(ModuleName::FILE_IO, "RLE数据卸载异常: " + std::string(e.what()));
        return false;
    }
}

TGAColor TGAImage::get(const int x, const int y) const {
    if (!data.size() || x < 0 || y < 0 || x >= w || y >= h) {
        Logger::get_instance().warn(ModuleName::TEXTURE, "TGA图像访问超出范围: (" + std::to_string(x) + ", " + std::to_string(y) + ")");
        return {};
    }
    TGAColor ret = {0, 0, 0, 0, bpp};
    const std::uint8_t *p = data.data() + (x + y * w) * bpp;
    for (int i = bpp; i--; ret.bgra[i] = p[i]);
    return ret;
}

void TGAImage::set(int x, int y, const TGAColor &c) {
    if (!data.size() || x < 0 || y < 0 || x >= w || y >= h) {
        Logger::get_instance().warn(ModuleName::TEXTURE, "TGA图像设置超出范围: (" + std::to_string(x) + ", " + std::to_string(y) + ")");
        return;
    }
    memcpy(data.data() + (x + y * w) * bpp, c.bgra, bpp);
}

void TGAImage::flip_horizontally() {
    for (int i=0; i<w/2; i++)
        for (int j=0; j<h; j++)
            for (int b=0; b<bpp; b++)
                std::swap(data[(i+j*w)*bpp+b], data[(w-1-i+j*w)*bpp+b]);
}

void TGAImage::flip_vertically() {
    for (int i=0; i<w; i++)
        for (int j=0; j<h/2; j++)
            for (int b=0; b<bpp; b++)
                std::swap(data[(i+j*w)*bpp+b], data[(i+(h-1-j)*w)*bpp+b]);
}

int TGAImage::width() const {
    return w;
}

int TGAImage::height() const {
    return h;
}

