#include <fstream>
#include <sstream>
#include <chrono>
#include <thread>
#include "model.h"
#include "error_handling.h"

Model::Model(const std::string filename) {
    try {
        // 检查文件路径是否合法
        if (!FileUtils::is_valid_path(filename)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "Invalid file path: " + filename);
            return;
        }
        
        // 检查文件是否存在且可读
        if (!FileUtils::file_exists(filename)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "File not found: " + filename);
            return;
        }
        
        if (!FileUtils::file_is_readable(filename)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "File not readable: " + filename);
            return;
        }
        
        // 检查文件扩展名是否支持
        std::vector<std::string> supported_extensions = {"obj"};
        if (!FileUtils::is_supported_extension(filename, supported_extensions)) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "Unsupported file extension: " + filename);
            return;
        }
        
        std::ifstream in;
        in.open(filename, std::ifstream::in);
        if (in.fail()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "Failed to open file: " + filename);
            return;
        }
        
        // 设置文件读取超时
        auto start_time = std::chrono::steady_clock::now();
        const int timeout_seconds = 30;
        
        std::string line;
        while (!in.eof()) {
            std::getline(in, line);
            
            auto elapsed_time = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - start_time).count();
            
            if (elapsed_time > timeout_seconds) {
                ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "File read timeout: " + filename);
                in.close();
                return;
            }
            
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
                vec3 n3 = n.xyz();
                if (!RenderUtils::is_normalized(n3)) {
                    ErrorHandler::get_instance().log(ErrorLevel::WARN, "Model", "Normal vector not normalized in file: " + filename);
                    n3 = normalized(n3);
                }
                norms.push_back(vec4(n3.x, n3.y, n3.z, 0));
            } else if (!line.compare(0, 3, "vt ")) {
                iss >> trash >> trash;
                vec2 uv;
                for (int i : {0,1}) iss >> uv[i];
                if (!RenderUtils::is_valid_uv(uv)) {
                    ErrorHandler::get_instance().log(ErrorLevel::WARN, "Model", "Texture coordinate out of range [0,1] in file: " + filename);
                    //  clamp UV coordinates to [0,1]
                    uv.x = std::max(0.0, std::min(1.0, uv.x));
                    uv.y = std::max(0.0, std::min(1.0, uv.y));
                }
                tex.push_back({uv.x, 1-uv.y});
            } else if (!line.compare(0, 2, "f ")) {
                int f,t,n, cnt = 0;
                iss >> trash;
                while (iss >> f >> trash >> t >> trash >> n) {
                    // 检查索引是否合法
                    if (!RenderUtils::is_valid_index(--f, (int)verts.size())) {
                        ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "Vertex index out of range in file: " + filename);
                        in.close();
                        return;
                    }
                    
                    if (!RenderUtils::is_valid_index(--t, (int)tex.size())) {
                        ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "Texture coordinate index out of range in file: " + filename);
                        in.close();
                        return;
                    }
                    
                    if (!RenderUtils::is_valid_index(--n, (int)norms.size())) {
                        ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "Normal vector index out of range in file: " + filename);
                        in.close();
                        return;
                    }
                    
                    facet_vrt.push_back(f);
                    facet_tex.push_back(t);
                    facet_nrm.push_back(n);
                    cnt++;
                }
                if (3!=cnt) {
                    ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "OBJ file is not triangulated: " + filename);
                    in.close();
                    return;
                }
            }
    }
        // 检查模型数据完整性
        if (verts.empty()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "No vertices found in file: " + filename);
            in.close();
            return;
        }
        
        if (facet_vrt.empty()) {
            ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "No faces found in file: " + filename);
            in.close();
            return;
        }
        
        if (tex.empty()) {
            ErrorHandler::get_instance().log(ErrorLevel::WARN, "Model", "No texture coordinates found in file: " + filename);
        }
        
        if (norms.empty()) {
            ErrorHandler::get_instance().log(ErrorLevel::WARN, "Model", "No normal vectors found in file: " + filename);
        }
        
        in.close();
        
        ErrorHandler::get_instance().log(ErrorLevel::INFO, "Model", "Successfully loaded model file: " + filename + ", vertices: " + std::to_string(nverts()) + ", faces: " + std::to_string(nfaces()));
        
        // 加载纹理
        auto load_texture = [&](const std::string suffix, TGAImage &img) {
            size_t dot = filename.find_last_of(".");
            if (dot==std::string::npos) {
                ErrorHandler::get_instance().log(ErrorLevel::WARN, "Model", "Failed to load texture: invalid filename format: " + filename);
                return;
            }
            std::string texfile = filename.substr(0,dot) + suffix;
            
            if (img.read_tga_file(texfile)) {
                ErrorHandler::get_instance().log(ErrorLevel::INFO, "Model", "Successfully loaded texture: " + texfile);
            } else {
                ErrorHandler::get_instance().log(ErrorLevel::WARN, "Model", "Failed to load texture: " + texfile + ", using default texture");
                // 创建默认纹理
                img = TGAImage(1, 1, TGAImage::RGB, TGAColor(255, 255, 255, 255));
            }
        };
        
        load_texture("_diffuse.tga",    diffusemap );
        load_texture("_nm_tangent.tga", normalmap);
        load_texture("_spec.tga",       specularmap);
    } catch (const std::exception& e) {
        ErrorHandler::get_instance().log(ErrorLevel::ERROR, "Model", "Exception while loading model: " + filename + ", error: " + e.what());
    }
}

int Model::nverts() const { return verts.size(); }
int Model::nfaces() const { return facet_vrt.size()/3; }

vec4 Model::vert(const int i) const {
    return verts[i];
}

vec4 Model::vert(const int iface, const int nthvert) const {
    return verts[facet_vrt[iface*3+nthvert]];
}

vec4 Model::normal(const int iface, const int nthvert) const {
    return norms[facet_nrm[iface*3+nthvert]];
}

vec4 Model::normal(const vec2 &uv) const {
    TGAColor c = normalmap.get(uv[0]*normalmap.width(), uv[1]*normalmap.height());
    return normalized(vec4{(double)c[2],(double)c[1],(double)c[0],0}*2./255. - vec4{1,1,1,0});
}

vec2 Model::uv(const int iface, const int nthvert) const {
    return tex[facet_tex[iface*3+nthvert]];
}

const TGAImage& Model::diffuse()  const { return diffusemap;  }
const TGAImage& Model::specular() const { return specularmap; }

