#include <iostream>
#include <cstring>
#include <chrono>
#include <thread>
#include "tgaimage.h"
#include "error_handling.h"

TGAImage::TGAImage(const int w, const int h, const int bpp, TGAColor c) : w(w), h(h), bpp(bpp), data(w*h*bpp, 0) {
    for (int j=0; j<h; j++)
        for (int i=0; i<w; i++)
            set(i, j, c);
}

bool TGAImage::read_tga_file(const std::string filename) {
    try {
        // 检查文件路径是否合法
        if (!FileUtils::is_valid_path(filename)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Invalid file path: " + filename);
            return false;
        }
        
        // 检查文件是否存在且可读
        if (!FileUtils::file_exists(filename)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "File not found: " + filename);
            return false;
        }
        
        if (!FileUtils::file_is_readable(filename)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "File not readable: " + filename);
            return false;
        }
        
        // 检查文件扩展名是否支持
        std::vector<std::string> supported_extensions = {"tga"};
        if (!FileUtils::is_supported_extension(filename, supported_extensions)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Unsupported file extension: " + filename);
            return false;
        }
        
        std::ifstream in;
        in.open(filename, std::ios::binary);
        if (!in.is_open()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Failed to open file: " + filename);
            return false;
        }
        
        // 设置文件读取超时
        auto start_time = std::chrono::steady_clock::now();
        const int timeout_seconds = 30;
        
        TGAHeader header;
        in.read(reinterpret_cast<char *>(&header), sizeof(header));
        
        auto elapsed_time = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - start_time).count();
        
        if (elapsed_time > timeout_seconds) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "File read timeout: " + filename);
            in.close();
            return false;
        }
        
        if (!in.good()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error reading header from file: " + filename);
            in.close();
            return false;
        }
        
        w   = header.width;
        h   = header.height;
        bpp = header.bitsperpixel>>3;
        
        if (w<=0 || h<=0 || (bpp!=GRAYSCALE && bpp!=RGB && bpp!=RGBA)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Invalid image dimensions or format: " + filename);
            in.close();
            return false;
        }
        
        size_t nbytes = bpp*w*h;
        
        // 检查文件大小是否合理
        std::size_t file_size = FileUtils::get_file_size(filename);
        if (file_size < sizeof(TGAHeader) + nbytes) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "File size is smaller than expected: " + filename);
            in.close();
            return false;
        }
        
        data = std::vector<std::uint8_t>(nbytes, 0);
        
        if (3==header.datatypecode || 2==header.datatypecode) {
            in.read(reinterpret_cast<char *>(data.data()), nbytes);
            
            elapsed_time = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - start_time).count();
            
            if (elapsed_time > timeout_seconds) {
                ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "File read timeout: " + filename);
                in.close();
                return false;
            }
            
            if (!in.good()) {
                ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error reading image data from file: " + filename);
                in.close();
                return false;
            }
        } else if (10==header.datatypecode||11==header.datatypecode) {
            if (!load_rle_data(in)) {
                ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error reading RLE data from file: " + filename);
                in.close();
                return false;
            }
        } else {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Unknown file format: " + filename + ", datatypecode: " + std::to_string((int)header.datatypecode));
            in.close();
            return false;
        }
        
        if (!(header.imagedescriptor & 0x20))
            flip_vertically();
        if (header.imagedescriptor & 0x10)
            flip_horizontally();
        
        ErrorHandler::get_instance().log(ErrorLevel::INFO, "TGAImage", "Successfully read TGA file: " + filename + ", dimensions: " + std::to_string(w) + "x" + std::to_string(h) + ", bpp: " + std::to_string(bpp*8));
        
        in.close();
        return true;
    } catch (const std::exception& e) {
        ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Exception while reading TGA file: " + filename + ", error: " + e.what());
        return false;
    }
}

bool TGAImage::load_rle_data(std::ifstream &in) {
    size_t pixelcount = w*h;
    size_t currentpixel = 0;
    size_t currentbyte  = 0;
    TGAColor colorbuffer;
    do {
        std::uint8_t chunkheader = 0;
        chunkheader = in.get();
        if (!in.good()) {
            std::cerr << "an error occured while reading the data\n";
            return false;
        }
        if (chunkheader<128) {
            chunkheader++;
            for (int i=0; i<chunkheader; i++) {
                in.read(reinterpret_cast<char *>(colorbuffer.bgra), bpp);
                if (!in.good()) {
                    std::cerr << "an error occured while reading the header\n";
                    return false;
                }
                for (int t=0; t<bpp; t++)
                    data[currentbyte++] = colorbuffer.bgra[t];
                currentpixel++;
                if (currentpixel>pixelcount) {
                    std::cerr << "Too many pixels read\n";
                    return false;
                }
            }
        } else {
            chunkheader -= 127;
            in.read(reinterpret_cast<char *>(colorbuffer.bgra), bpp);
            if (!in.good()) {
                std::cerr << "an error occured while reading the header\n";
                return false;
            }
            for (int i=0; i<chunkheader; i++) {
                for (int t=0; t<bpp; t++)
                    data[currentbyte++] = colorbuffer.bgra[t];
                currentpixel++;
                if (currentpixel>pixelcount) {
                    std::cerr << "Too many pixels read\n";
                    return false;
                }
            }
        }
    } while (currentpixel < pixelcount);
    return true;
}

bool TGAImage::write_tga_file(const std::string filename, const bool vflip, const bool rle) const {
    try {
        // 检查文件路径是否合法
        if (!FileUtils::is_valid_path(filename)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Invalid file path: " + filename);
            return false;
        }
        
        // 检查文件是否可写
        if (FileUtils::file_exists(filename) && !FileUtils::file_is_writable(filename)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "File not writable: " + filename);
            return false;
        }
        
        // 检查文件扩展名是否支持
        std::vector<std::string> supported_extensions = {"tga"};
        if (!FileUtils::is_supported_extension(filename, supported_extensions)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Unsupported file extension: " + filename);
            return false;
        }
        
        // 检查图像数据是否为空
        if (data.empty() || w <= 0 || h <= 0 || bpp <= 0) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Invalid image data for writing: " + filename);
            return false;
        }
        
        constexpr std::uint8_t developer_area_ref[4] = {0, 0, 0, 0};
        constexpr std::uint8_t extension_area_ref[4] = {0, 0, 0, 0};
        constexpr std::uint8_t footer[18] = {'T','R','U','E','V','I','S','I','O','N','-','X','F','I','L','E','.','\0'};
        
        std::ofstream out;
        out.open(filename, std::ios::binary);
        if (!out.is_open()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Failed to open file for writing: " + filename);
            return false;
        }
        
        // 设置文件写入超时
        auto start_time = std::chrono::steady_clock::now();
        const int timeout_seconds = 30;
        
        TGAHeader header = {};
        header.bitsperpixel = bpp<<3;
        header.width  = w;
        header.height = h;
        header.datatypecode = (bpp==GRAYSCALE ? (rle?11:3) : (rle?10:2));
        header.imagedescriptor = vflip ? 0x00 : 0x20; // top-left or bottom-left origin
        
        out.write(reinterpret_cast<const char *>(&header), sizeof(header));
        
        auto elapsed_time = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - start_time).count();
        
        if (elapsed_time > timeout_seconds) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "File write timeout: " + filename);
            out.close();
            return false;
        }
        
        if (!out.good()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error writing header to file: " + filename);
            out.close();
            return false;
        }
        
        if (!rle) {
            out.write(reinterpret_cast<const char *>(data.data()), w*h*bpp);
            
            elapsed_time = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - start_time).count();
            
            if (elapsed_time > timeout_seconds) {
                ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "File write timeout: " + filename);
                out.close();
                return false;
            }
            
            if (!out.good()) {
                ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error writing image data to file: " + filename);
                out.close();
                return false;
            }
        } else if (!unload_rle_data(out)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error writing RLE data to file: " + filename);
            out.close();
            return false;
        }
        
        out.write(reinterpret_cast<const char *>(developer_area_ref), sizeof(developer_area_ref));
        if (!out.good()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error writing developer area to file: " + filename);
            out.close();
            return false;
        }
        
        out.write(reinterpret_cast<const char *>(extension_area_ref), sizeof(extension_area_ref));
        if (!out.good()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error writing extension area to file: " + filename);
            out.close();
            return false;
        }
        
        out.write(reinterpret_cast<const char *>(footer), sizeof(footer));
        if (!out.good()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Error writing footer to file: " + filename);
            out.close();
            return false;
        }
        
        out.close();
        
        ErrorHandler::get_instance().log(ErrorLevel::INFO, "TGAImage", "Successfully wrote TGA file: " + filename + ", dimensions: " + std::to_string(w) + "x" + std::to_string(h) + ", bpp: " + std::to_string(bpp*8));
        
        return true;
    } catch (const std::exception& e) {
        ErrorHandler::get_instance().log(ErrorLevel::ERROR, "TGAImage", "Exception while writing TGA file: " + filename + ", error: " + e.what());
        return false;
    }
}

bool TGAImage::unload_rle_data(std::ofstream &out) const {
    const std::uint8_t max_chunk_length = 128;
    size_t npixels = w*h;
    size_t curpix = 0;
    while (curpix<npixels) {
        size_t chunkstart = curpix*bpp;
        size_t curbyte = curpix*bpp;
        std::uint8_t run_length = 1;
        bool raw = true;
        while (curpix+run_length<npixels && run_length<max_chunk_length) {
            bool succ_eq = true;
            for (int t=0; succ_eq && t<bpp; t++)
                succ_eq = (data[curbyte+t]==data[curbyte+t+bpp]);
            curbyte += bpp;
            if (1==run_length)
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
        out.put(raw ? run_length-1 : run_length+127);
        if (!out.good()) return false;
        out.write(reinterpret_cast<const char *>(data.data()+chunkstart), (raw?run_length*bpp:bpp));
        if (!out.good()) return false;
    }
    return true;
}

TGAColor TGAImage::get(const int x, const int y) const {
    if (!data.size() || x<0 || y<0 || x>=w || y>=h) return {};
    TGAColor ret = {0, 0, 0, 0, bpp};
    const std::uint8_t *p = data.data()+(x+y*w)*bpp;
    for (int i=bpp; i--; ret.bgra[i] = p[i]);
    return ret;
}

void TGAImage::set(int x, int y, const TGAColor &c) {
    if (!data.size() || x<0 || y<0 || x>=w || y>=h) return;
    memcpy(data.data()+(x+y*w)*bpp, c.bgra, bpp);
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

