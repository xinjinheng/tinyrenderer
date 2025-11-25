#include <iostream>
#include <cstring>
#include "tgaimage.h"

TGAImage::TGAImage(const int w, const int h, const int bpp, TGAColor c) : w(w), h(h), bpp(bpp), data(w*h*bpp, 0) {
    for (int j=0; j<h; j++)
        for (int i=0; i<w; i++)
            set(i, j, c);
}

void TGAImage::read_tga_file(const std::string filename) {
    // 验证文件路径
    if (!isValidFilePath(filename)) {
        THROW_FILE_EXCEPTION("Invalid file path", filename);
    }
    
    if (!fileExists(filename)) {
        THROW_FILE_EXCEPTION("File does not exist", filename);
    }
    
    if (!hasReadPermission(filename)) {
        THROW_FILE_EXCEPTION("No read permission for file", filename);
    }
    
    std::ifstream in;
    in.open(filename, std::ios::binary);
    if (!in.is_open()) {
        THROW_FILE_EXCEPTION("Failed to open file", filename);
    }
    
    // 设置超时
    in.rdbuf()->pubsetbuf(nullptr, 0);
    in.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    
    try {
        TGAHeader header;
        in.read(reinterpret_cast<char *>(&header), sizeof(header));
        
        w   = header.width;
        h   = header.height;
        bpp = header.bitsperpixel>>3;
        
        if (w<=0 || h<=0 || (bpp!=GRAYSCALE && bpp!=RGB && bpp!=RGBA)) {
            THROW_FILE_EXCEPTION("Invalid image dimensions or format", filename);
        }
        
        size_t nbytes = bpp*w*h;
        data = std::vector<std::uint8_t>(nbytes, 0);
        
        if (3==header.datatypecode || 2==header.datatypecode) {
            in.read(reinterpret_cast<char *>(data.data()), nbytes);
        } else if (10==header.datatypecode||11==header.datatypecode) {
            if (!load_rle_data(in)) {
                THROW_FILE_EXCEPTION("Failed to load RLE data", filename);
            }
        } else {
            THROW_FILE_EXCEPTION("Unknown file format: " + std::to_string((int)header.datatypecode), filename);
        }
        
        if (!(header.imagedescriptor & 0x20))
            flip_vertically();
        if (header.imagedescriptor & 0x10)
            flip_horizontally();
            
        LOG_INFO("TGAImage", "Successfully read TGA file: " + filename + ", dimensions: " + std::to_string(w) + "x" + std::to_string(h) + ", bpp: " + std::to_string(bpp*8));
    } catch (const std::ios_base::failure& e) {
        THROW_FILE_EXCEPTION("IO error while reading file: " + std::string(e.what()), filename);
    }
}

bool TGAImage::load_rle_data(std::ifstream &in) {
    size_t pixelcount = w*h;
    size_t currentpixel = 0;
    size_t currentbyte  = 0;
    TGAColor colorbuffer;
    
    try {
        do {
            std::uint8_t chunkheader = 0;
            chunkheader = in.get();
            
            if (chunkheader<128) {
                chunkheader++;
                for (int i=0; i<chunkheader; i++) {
                    in.read(reinterpret_cast<char *>(colorbuffer.bgra), bpp);
                    for (int t=0; t<bpp; t++)
                        data[currentbyte++] = colorbuffer.bgra[t];
                    currentpixel++;
                    if (currentpixel>pixelcount) {
                        LOG_ERROR("TGAImage", "Too many pixels read from RLE data");
                        return false;
                    }
                }
            } else {
                chunkheader -= 127;
                in.read(reinterpret_cast<char *>(colorbuffer.bgra), bpp);
                for (int i=0; i<chunkheader; i++) {
                    for (int t=0; t<bpp; t++)
                        data[currentbyte++] = colorbuffer.bgra[t];
                    currentpixel++;
                    if (currentpixel>pixelcount) {
                        LOG_ERROR("TGAImage", "Too many pixels read from RLE data");
                        return false;
                    }
                }
            }
        } while (currentpixel < pixelcount);
    } catch (const std::ios_base::failure& e) {
        LOG_ERROR("TGAImage", "IO error while loading RLE data: " + std::string(e.what()));
        return false;
    }
    
    return true;
}

void TGAImage::write_tga_file(const std::string filename, const bool vflip, const bool rle) const {
    // 验证文件路径
    if (!isValidFilePath(filename)) {
        THROW_FILE_EXCEPTION("Invalid file path", filename);
    }
    
    if (!hasWritePermission(filename)) {
        THROW_FILE_EXCEPTION("No write permission for file", filename);
    }
    
    constexpr std::uint8_t developer_area_ref[4] = {0, 0, 0, 0};
    constexpr std::uint8_t extension_area_ref[4] = {0, 0, 0, 0};
    constexpr std::uint8_t footer[18] = {'T','R','U','E','V','I','S','I','O','N','-','X','F','I','L','E','.','\0'};
    std::ofstream out;
    out.open(filename, std::ios::binary);
    if (!out.is_open()) {
        THROW_FILE_EXCEPTION("Failed to open file for writing", filename);
    }
    
    out.exceptions(std::ofstream::failbit | std::ofstream::badbit);
    
    try {
        TGAHeader header = {};
        header.bitsperpixel = bpp<<3;
        header.width  = w;
        header.height = h;
        header.datatypecode = (bpp==GRAYSCALE ? (rle?11:3) : (rle?10:2));
        header.imagedescriptor = vflip ? 0x00 : 0x20; // top-left or bottom-left origin
        out.write(reinterpret_cast<const char *>(&header), sizeof(header));
        
        if (!rle) {
            out.write(reinterpret_cast<const char *>(data.data()), w*h*bpp);
        } else if (!unload_rle_data(out)) {
            THROW_FILE_EXCEPTION("Failed to write RLE data", filename);
        }
        
        out.write(reinterpret_cast<const char *>(developer_area_ref), sizeof(developer_area_ref));
        out.write(reinterpret_cast<const char *>(extension_area_ref), sizeof(extension_area_ref));
        out.write(reinterpret_cast<const char *>(footer), sizeof(footer));
        
        LOG_INFO("TGAImage", "Successfully wrote TGA file: " + filename + ", dimensions: " + std::to_string(w) + "x" + std::to_string(h) + ", bpp: " + std::to_string(bpp*8));
    } catch (const std::ios_base::failure& e) {
        THROW_FILE_EXCEPTION("IO error while writing file: " + std::string(e.what()), filename);
    }
}

bool TGAImage::unload_rle_data(std::ofstream &out) const {
    const std::uint8_t max_chunk_length = 128;
    size_t npixels = w*h;
    size_t curpix = 0;
    
    try {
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
            out.write(reinterpret_cast<const char *>(data.data()+chunkstart), (raw?run_length*bpp:bpp));
        }
    } catch (const std::ios_base::failure& e) {
        LOG_ERROR("TGAImage", "IO error while unloading RLE data: " + std::string(e.what()));
        return false;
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

