#include <fstream>
#include <sstream>
#include <stdexcept>
#include "model.h"
#include "error_handling.h"

Model::Model(const std::string filename) {
    try {
        // 检查文件路径合法性
        if (!FileUtils::is_valid_path(filename)) {
            throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "无效的文件路径: " + filename);
        }
        
        // 检查文件是否存在
        if (!FileUtils::file_exists(filename)) {
            throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "文件不存在: " + filename);
        }
        
        // 检查文件是否可读
        if (!FileUtils::is_file_readable(filename)) {
            throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "文件不可读: " + filename);
        }
        
        std::ifstream in;
        in.open(filename, std::ifstream::in);
        if (in.fail()) {
            throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "无法打开文件: " + filename);
        }
        
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream iss(line.c_str());
            char trash;
            if (!line.compare(0, 2, "v ")) {
                iss >> trash;
                vec4 v = {0,0,0,1};
                for (int i : {0,1,2}) iss >> v[i];
                verts.push_back(v);
            } else if (!line.compare(0, 3, "vn ")) {
                iss >> trash >> trash;
                vec4 n;
                for (int i : {0,1,2}) iss >> n[i];
                norms.push_back(normalized(n));
            } else if (!line.compare(0, 3, "vt ")) {
                iss >> trash >> trash;
                vec2 uv;
                for (int i : {0,1}) iss >> uv[i];
                // 检查纹理坐标是否在[0,1]范围内
                if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
                    Logger::get_instance().warn(ModuleName::MODEL_LOADING, "纹理坐标超出范围 [0,1]: (" + std::to_string(uv.x) + ", " + std::to_string(uv.y) + ")");
                    // 裁剪纹理坐标到[0,1]范围
                    uv.x = std::max(0.0, std::min(1.0, uv.x));
                    uv.y = std::max(0.0, std::min(1.0, uv.y));
                }
                tex.push_back({uv.x, 1-uv.y});
            } else if (!line.compare(0, 2, "f ")) {
                int f,t,n, cnt = 0;
                iss >> trash;
                while (iss >> f >> trash >> t >> trash >> n) {
                    // 检查索引值是否超出数组范围
                    if (--f >= (int)verts.size() || f < 0) {
                        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "顶点索引超出范围: " + std::to_string(f + 1));
                    }
                    if (--t >= (int)tex.size() || t < 0) {
                        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "纹理坐标索引超出范围: " + std::to_string(t + 1));
                    }
                    if (--n >= (int)norms.size() || n < 0) {
                        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "法向量索引超出范围: " + std::to_string(n + 1));
                    }
                    
                    facet_vrt.push_back(f);
                    facet_tex.push_back(t);
                    facet_nrm.push_back(n);
                    cnt++;
                }
                if (3 != cnt) {
                    throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "OBJ文件必须是三角形化的，当前面有 " + std::to_string(cnt) + " 个顶点");
                }
            }
        }
        
        // 验证顶点数、面数的合理性
        if (verts.empty()) {
            throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "OBJ文件中没有顶点数据");
        }
        if (nfaces() == 0) {
            throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "OBJ文件中没有面数据");
        }
        
        Logger::get_instance().info(ModuleName::MODEL_LOADING, "模型加载成功: " + filename + ", 顶点数: " + std::to_string(nverts()) + ", 面数: " + std::to_string(nfaces()));
        
        auto load_texture = [&filename](const std::string suffix, TGAImage &img) {
            size_t dot = filename.find_last_of(".");
            if (dot == std::string::npos) return;
            std::string texfile = filename.substr(0, dot) + suffix;
            
            try {
                if (img.read_tga_file(texfile.c_str())) {
                    Logger::get_instance().info(ModuleName::TEXTURE, "纹理加载成功: " + texfile);
                } else {
                    ErrorRecovery::handle_texture_load_failure(ModuleName::TEXTURE, texfile, img);
                }
            } catch (const std::exception& e) {
                ErrorRecovery::handle_texture_load_failure(ModuleName::TEXTURE, texfile, img);
            }
        };
        
        load_texture("_diffuse.tga", diffusemap);
        load_texture("_nm_tangent.tga", normalmap);
        load_texture("_spec.tga", specularmap);
        
    } catch (const TinyRendererException& e) {
        // 重新抛出异常，让调用者处理
        throw;
    } catch (const std::exception& e) {
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::MODEL_LOADING, "模型加载失败: " + std::string(e.what()));
    }
}

int Model::nverts() const { return verts.size(); }
int Model::nfaces() const { return facet_vrt.size()/3; }

vec4 Model::vert(const int i) const {
    MemoryUtils::check_bounds(i, verts.size(), ModuleName::MODEL_LOADING, "顶点索引访问");
    return verts[i];
}

vec4 Model::vert(const int iface, const int nthvert) const {
    MemoryUtils::check_bounds(iface, nfaces(), ModuleName::MODEL_LOADING, "面索引访问");
    MemoryUtils::check_bounds(nthvert, 3, ModuleName::MODEL_LOADING, "顶点索引访问");
    size_t index = iface * 3 + nthvert;
    MemoryUtils::check_bounds(index, facet_vrt.size(), ModuleName::MODEL_LOADING, "面顶点索引访问");
    return verts[facet_vrt[index]];
}

vec4 Model::normal(const int iface, const int nthvert) const {
    MemoryUtils::check_bounds(iface, nfaces(), ModuleName::MODEL_LOADING, "面索引访问");
    MemoryUtils::check_bounds(nthvert, 3, ModuleName::MODEL_LOADING, "顶点索引访问");
    size_t index = iface * 3 + nthvert;
    MemoryUtils::check_bounds(index, facet_nrm.size(), ModuleName::MODEL_LOADING, "面法向量索引访问");
    return norms[facet_nrm[index]];
}

vec4 Model::normal(const vec2 &uv) const {
    // 检查纹理坐标是否在[0,1]范围内
    double u = std::max(0.0, std::min(1.0, uv.x));
    double v = std::max(0.0, std::min(1.0, uv.y));
    
    int x = static_cast<int>(u * normalmap.width());
    int y = static_cast<int>(v * normalmap.height());
    
    // 确保坐标在纹理范围内
    x = std::max(0, std::min(x, normalmap.width() - 1));
    y = std::max(0, std::min(y, normalmap.height() - 1));
    
    TGAColor c = normalmap.get(x, y);
    return normalized(vec4{(double)c[2],(double)c[1],(double)c[0],0}*2./255. - vec4{1,1,1,0});
}

vec2 Model::uv(const int iface, const int nthvert) const {
    MemoryUtils::check_bounds(iface, nfaces(), ModuleName::MODEL_LOADING, "面索引访问");
    MemoryUtils::check_bounds(nthvert, 3, ModuleName::MODEL_LOADING, "顶点索引访问");
    size_t index = iface * 3 + nthvert;
    MemoryUtils::check_bounds(index, facet_tex.size(), ModuleName::MODEL_LOADING, "面纹理坐标索引访问");
    return tex[facet_tex[index]];
}

const TGAImage& Model::diffuse()  const { return diffusemap;  }
const TGAImage& Model::specular() const { return specularmap; }

