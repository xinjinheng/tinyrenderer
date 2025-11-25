#include <fstream>
#include <sstream>
#include "model.h"

Model::Model(const std::string filename) {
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
    in.open(filename, std::ifstream::in);
    if (!in.is_open()) {
        THROW_FILE_EXCEPTION("Failed to open file", filename);
    }
    
    in.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    
    try {
        std::string line;
        while (std::getline(in, line)) {
            std::istringstream iss(line);
            char trash;
            
            if (line.empty()) continue;
            
            if (line[0] == '#') continue; // 跳过注释
            
            if (line.compare(0, 2, "v ") == 0) {
                iss >> trash;
                vec4 v = {0,0,0,1};
                for (int i : {0,1,2}) {
                    if (!(iss >> v[i])) {
                        THROW_FILE_EXCEPTION("Invalid vertex data", filename);
                    }
                }
                verts.push_back(v);
            } else if (line.compare(0, 3, "vn ") == 0) {
                iss >> trash >> trash;
                vec4 n;
                for (int i : {0,1,2}) {
                    if (!(iss >> n[i])) {
                        THROW_FILE_EXCEPTION("Invalid normal data", filename);
                    }
                }
                norms.push_back(normalized(n));
            } else if (line.compare(0, 3, "vt ") == 0) {
                iss >> trash >> trash;
                vec2 uv;
                for (int i : {0,1}) {
                    if (!(iss >> uv[i])) {
                        THROW_FILE_EXCEPTION("Invalid texture coordinate data", filename);
                    }
                }
                // 验证纹理坐标在[0,1]范围内
                if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
                    LOG_WARN("Model", "Texture coordinate out of range [0,1] in file: " + filename);
                    // 裁剪到有效范围
                    uv.x = std::max(0.0, std::min(1.0, uv.x));
                    uv.y = std::max(0.0, std::min(1.0, uv.y));
                }
                tex.push_back({uv.x, 1-uv.y});
            } else if (line.compare(0, 2, "f ") == 0) {
                iss >> trash;
                int f,t,n, cnt = 0;
                while (iss >> f >> trash >> t >> trash >> n) {
                    facet_vrt.push_back(--f);
                    facet_tex.push_back(--t);
                    facet_nrm.push_back(--n);
                    cnt++;
                }
                if (3 != cnt) {
                    THROW_FILE_EXCEPTION("Obj file is not triangulated", filename);
                }
            }
        }
        
        // 数据完整性校验
        if (verts.empty()) {
            THROW_FILE_EXCEPTION("No vertices found in obj file", filename);
        }
        
        if (facet_vrt.empty()) {
            THROW_FILE_EXCEPTION("No faces found in obj file", filename);
        }
        
        // 验证索引值不超出数组范围
        for (size_t i = 0; i < facet_vrt.size(); i++) {
            if (facet_vrt[i] < 0 || facet_vrt[i] >= (int)verts.size()) {
                THROW_FILE_EXCEPTION("Vertex index out of range", filename);
            }
            
            if (facet_tex[i] < 0 || facet_tex[i] >= (int)tex.size()) {
                LOG_WARN("Model", "Texture coordinate index out of range, using default (0,0)");
                facet_tex[i] = 0;
                // 确保至少有一个纹理坐标
                if (tex.empty()) {
                    tex.push_back({0.0, 0.0});
                }
            }
            
            if (facet_nrm[i] < 0 || facet_nrm[i] >= (int)norms.size()) {
                LOG_WARN("Model", "Normal index out of range, using default normal");
                facet_nrm[i] = 0;
                // 确保至少有一个法向量
                if (norms.empty()) {
                    norms.push_back(vec4{0.0, 0.0, 1.0, 0.0});
                }
            }
        }
        
        LOG_INFO("Model", "Successfully loaded model: " + filename + ", vertices: " + std::to_string(nverts()) + ", faces: " + std::to_string(nfaces()));
        
        // 加载纹理
        auto load_texture = [&filename](const std::string suffix, TGAImage &img) {
            size_t dot = filename.find_last_of(".");
            if (dot == std::string::npos) return;
            std::string texfile = filename.substr(0, dot) + suffix;
            
            try {
                img.read_tga_file(texfile);
            } catch (const FileException& e) {
                LOG_WARN("Model", "Failed to load texture: " + texfile + ", using default texture");
                // 创建默认纹理
                img = TGAImage(64, 64, TGAImage::RGB, TGAColor{128, 128, 128, 255});
            }
        };
        
        load_texture("_diffuse.tga", diffusemap);
        load_texture("_nm_tangent.tga", normalmap);
        load_texture("_spec.tga", specularmap);
        
    } catch (const std::ios_base::failure& e) {
        THROW_FILE_EXCEPTION("IO error while reading obj file: " + std::string(e.what()), filename);
    }
}

Model::~Model() {
    // 清理资源
    verts.clear();
    norms.clear();
    tex.clear();
    facet_vrt.clear();
    facet_tex.clear();
    facet_nrm.clear();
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
    // 确保纹理坐标在[0,1]范围内
    double u = std::max(0.0, std::min(1.0, uv[0]));
    double v = std::max(0.0, std::min(1.0, uv[1]));
    
    TGAColor c = normalmap.get(u*normalmap.width(), v*normalmap.height());
    return normalized(vec4{(double)c[2],(double)c[1],(double)c[0],0}*2./255. - vec4{1,1,1,0});
}

vec2 Model::uv(const int iface, const int nthvert) const {
    return tex[facet_tex[iface*3+nthvert]];
}

const TGAImage& Model::diffuse()  const { return diffusemap;  }
const TGAImage& Model::specular() const { return specularmap; }

