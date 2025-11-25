#include <iostream>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <string>
#include <algorithm>
#include "tgaimage.h"
#include "model.h"
#include "our_gl.h"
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
        Logger::getInstance().setLogLevel(LogLevel::INFO);
        Logger::getInstance().setLogFile("tinyrenderer.log");
        
        // 初始化渲染监控
        RenderMonitor::getInstance().setRenderTimeout(300); // 5分钟超时
        
        LOG_INFO("Main", "TinyRenderer started");
        
        // 处理命令行参数
        if (argc < 2) {
            LOG_ERROR("Main", "Usage: " << argv[0] << " obj/model.obj [config.json]");
            std::cerr << "Usage: " << argv[0] << " obj/model.obj [config.json]" << std::endl;
            return 1;
        }
        
        // 验证输入文件格式
        std::string modelPath = argv[1];
        if (modelPath.substr(modelPath.find_last_of(".") + 1) != "obj") {
            LOG_ERROR("Main", "Unsupported model file format: " << modelPath);
            std::cerr << "Error: Unsupported model file format. Please provide an .obj file." << std::endl;
            return 1;
        }
        
        // 加载配置文件（如果提供）
        if (argc >= 3) {
            std::string configPath = argv[2];
            if (configPath.substr(configPath.find_last_of(".") + 1) != "json") {
                LOG_WARN("Main", "Unsupported config file format: " << configPath << ", using default settings");
            } else {
                try {
                    // TODO: 实现JSON配置文件加载
                    LOG_INFO("Main", "Loading config file: " << configPath);
                } catch (const std::exception& e) {
                    LOG_ERROR("Main", "Failed to load config file: " << e.what() << ", using default settings");
                }
            }
        }
        
        // 加载模型
        LOG_INFO("Main", "Loading model: " << modelPath);
        Model model(modelPath.c_str());
        LOG_INFO("Main", "Model loaded successfully: " << model.nverts() << " vertices, " << model.nfaces() << " faces");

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

        LOG_INFO("Main", "Starting rendering");
        RenderMonitor::getInstance().startRender();
        
        PhongShader shader(light, model);
        for (int f=0; f<model.nfaces(); f++) {      // iterate through all facets
            // 检查渲染超时
            if (RenderMonitor::getInstance().isRenderTimeout()) {
                LOG_ERROR("Main", "Render timeout detected, stopping");
                break;
            }
            
            Triangle clip = { shader.vertex(f, 0),  // assemble the primitive
                              shader.vertex(f, 1),
                              shader.vertex(f, 2) };
            rasterize(clip, shader, framebuffer);   // rasterize the primitive
        }
        
        RenderMonitor::getInstance().stopRender();
        LOG_INFO("Main", "Rendering completed in " << RenderMonitor::getInstance().getRenderTime() << " seconds");

        // 保存输出图像
        LOG_INFO("Main", "Saving output image: framebuffer.tga");
        framebuffer.write_tga_file("framebuffer.tga");
        
        LOG_INFO("Main", "TinyRenderer exited successfully");
        return 0;
    } catch (const TinyRendererException& e) {
        LOG_FATAL("Main", "TinyRenderer exception: " << e.what());
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    } catch (const std::exception& e) {
        LOG_FATAL("Main", "Standard exception: " << e.what());
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        LOG_FATAL("Main", "Unknown exception occurred");
        std::cerr << "Error: Unknown exception occurred" << std::endl;
        return 1;
    }
}

