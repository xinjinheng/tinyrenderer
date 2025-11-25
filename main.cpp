#include "our_gl.h"
#include "model.h"
#include <stdexcept>
#include "error_handling.h"

extern mat<4,4> ModelView, Perspective; // "OpenGL" state matrices and
extern std::vector<double> zbuffer;     // the depth buffer

struct PhongShader : IShader {
    const Model &model;
    vec4 l;              // light direction in eye coordinates
    vec2  varying_uv[3]; // triangle uv coordinates, written by the vertex shader, read by the fragment shader
    vec4 varying_nrm[3]; // normal per vertex to be interpolated by the fragment shader
    vec4 tri[3];         // triangle in view coordinates

    PhongShader(const vec3 light, const Model &m) : model(m) {
        l = normalized((ModelView*vec4{light.x, light.y, light.z, 0.})); // transform the light vector to view coordinates
    }

    virtual vec4 vertex(const int face, const int vert) {
        varying_uv[vert]  = model.uv(face, vert);
        varying_nrm[vert] = ModelView.invert_transpose() * model.normal(face, vert);
        vec4 gl_Position = ModelView * model.vert(face, vert);
        tri[vert] = gl_Position;
        return Perspective * gl_Position;                         // in clip coordinates
    }

    virtual std::pair<bool,TGAColor> fragment(const vec3 bar) const {
        mat<2,4> E = { tri[1]-tri[0], tri[2]-tri[0] };
        mat<2,2> U = { varying_uv[1]-varying_uv[0], varying_uv[2]-varying_uv[0] };
        mat<2,4> T = U.invert() * E;
        mat<4,4> D = {normalized(T[0]),  // tangent vector
                      normalized(T[1]),  // bitangent vector
                      normalized(varying_nrm[0]*bar[0] + varying_nrm[1]*bar[1] + varying_nrm[2]*bar[2]), // interpolated normal
                      {0,0,0,1}}; // Darboux frame
        vec2 uv = varying_uv[0] * bar[0] + varying_uv[1] * bar[1] + varying_uv[2] * bar[2];
        vec4 n = normalized(D.transpose() * model.normal(uv));
        vec4 r = normalized(n * (n * l)*2 - l);                   // reflected light direction
        double ambient  = .4;                                     // ambient light intensity
        double diffuse  = 1.*std::max(0., n * l);                 // diffuse light intensity
        double specular = (.5+2.*sample2D(model.specular(), uv)[0]/255.) * std::pow(std::max(r.z, 0.), 35);  // specular intensity, note that the camera lies on the z-axis (in eye coordinates), therefore simple r.z, since (0,0,1)*(r.x, r.y, r.z) = r.z
        TGAColor gl_FragColor = sample2D(model.diffuse(), uv);
        for (int channel : {0,1,2})
            gl_FragColor[channel] = std::min<int>(255, gl_FragColor[channel]*(ambient + diffuse + specular));
        return {false, gl_FragColor};                             // do not discard the pixel
    }
};

int main(int argc, char** argv) {
    try {
        // 初始化日志系统
        Logger::get_instance().set_log_level(ErrorLevel::INFO);
        Logger::get_instance().info(ModuleName::OTHER, "TinyRenderer 启动");
        
        // 验证命令行参数
        if (argc < 2) {
            Logger::get_instance().error(ModuleName::APPLICATION, "缺少命令行参数: 请指定OBJ模型文件路径");
            std::cout << "Usage: " << argv[0] << " obj/model.obj" << std::endl;
            return 1;
        }
        
        // 验证输入文件格式
        for (int m = 1; m < argc; m++) {
            std::string filename = argv[m];
            if (filename.size() < 4 || filename.substr(filename.size() - 4) != ".obj") {
                Logger::get_instance().warn(ModuleName::APPLICATION, "非OBJ格式文件: " + filename);
            }
            
            // 检查文件路径合法性
            if (!FileUtils::is_valid_path(filename)) {
                Logger::get_instance().error(ModuleName::APPLICATION, "无效的文件路径: " + filename);
                return 1;
            }
            
            // 检查文件是否存在
            if (!FileUtils::file_exists(filename)) {
                Logger::get_instance().error(ModuleName::APPLICATION, "文件不存在: " + filename);
                return 1;
            }
            
            // 检查文件是否可读
            if (!FileUtils::is_file_readable(filename)) {
                Logger::get_instance().error(ModuleName::APPLICATION, "文件不可读: " + filename);
                return 1;
            }
        }
        
        constexpr int width  = 800;      // output image size
        constexpr int height = 800;
        constexpr vec3  light{ 1, 1, 1}; // light source
        constexpr vec3    eye{-1, 0, 2}; // camera position
        constexpr vec3 center{ 0, 0, 0}; // camera direction
        constexpr vec3     up{ 0, 1, 0}; // camera up vector

        lookat(eye, center, up);                                   // build the ModelView   matrix
        init_perspective(norm(eye-center));                        // build the Perspective matrix
        init_viewport(width/16, height/16, width*7/8, height*7/8); // build the Viewport    matrix
        init_zbuffer(width, height);
        TGAImage framebuffer(width, height, TGAImage::RGB, {177, 195, 209, 255});
        
        // 初始化渲染监控
        RenderingMonitor monitor(5 * 60 * 1000); // 5分钟超时

        for (int m=1; m<argc; m++) {                    // iterate through all input objects
            std::string filename = argv[m];
            Logger::get_instance().info(ModuleName::APPLICATION, "加载模型: " + filename);
            
            Model model(filename);                       // load the data
            PhongShader shader(light, model);
            
            Logger::get_instance().info(ModuleName::APPLICATION, "开始渲染模型: " + filename + ", 面数: " + std::to_string(model.nfaces()));
            
            for (int f=0; f<model.nfaces(); f++) {      // iterate through all facets
                // 检查渲染超时
                if (monitor.is_timeout()) {
                    Logger::get_instance().error(ModuleName::RENDERING, "渲染超时, 中断渲染");
                    return 1;
                }
                
                Triangle clip = { shader.vertex(f, 0),  // assemble the primitive
                                  shader.vertex(f, 1),
                                  shader.vertex(f, 2) };
                rasterize(clip, shader, framebuffer);   // rasterize the primitive
            }
            
            Logger::get_instance().info(ModuleName::APPLICATION, "模型渲染完成: " + filename);
        }

        Logger::get_instance().info(ModuleName::APPLICATION, "开始写入帧缓冲到文件: framebuffer.tga");
        if (!framebuffer.write_tga_file("framebuffer.tga")) {
            Logger::get_instance().error(ModuleName::APPLICATION, "写入帧缓冲文件失败");
            return 1;
        }
        Logger::get_instance().info(ModuleName::APPLICATION, "帧缓冲文件写入成功");
        
        Logger::get_instance().info(ModuleName::APPLICATION, "TinyRenderer 正常退出");
        return 0;
        
    } catch (const TinyRendererException& e) {
        Logger::get_instance().fatal(ModuleName::APPLICATION, "TinyRenderer 异常退出: " + std::string(e.what()));
        return 1;
    } catch (const std::exception& e) {
        Logger::get_instance().fatal(ModuleName::APPLICATION, "TinyRenderer 未知异常退出: " + std::string(e.what()));
        return 1;
    } catch (...) {
        Logger::get_instance().fatal(ModuleName::APPLICATION, "TinyRenderer 致命错误退出");
        return 1;
    }
}

