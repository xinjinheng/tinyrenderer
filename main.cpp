#include "our_gl.h"
#include "model.h"
#include "error_handling.h"
#include <chrono>
#include <thread>
#include <atomic>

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

// 渲染超时控制函数
void render_timeout(std::atomic<bool>& stop_flag, int timeout_seconds) {
    std::this_thread::sleep_for(std::chrono::seconds(timeout_seconds));
    if (!stop_flag.load()) {
        stop_flag.store(true);
        std::stringstream ss;
        ss << "Rendering timed out after " << timeout_seconds << " seconds";
        ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", ss.str());
    }
}

int main(int argc, char** argv) {
    // 初始化错误处理模块
    ErrorHandler::get_instance().set_log_level(ErrorLevel::INFO);
    ErrorHandler::get_instance().set_log_file("tinyrenderer.log");

    try {
        // 验证命令行参数
        if (argc < 2) {
            std::stringstream ss;
            ss << "Insufficient command line arguments. Expected at least 1 model file.";
            ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", ss.str());
            std::cerr << "Usage: " << argv[0] << " obj/model.obj [obj/model2.obj ...]" << std::endl;
            return 1;
        }

        // 验证输入文件格式
        for (int m = 1; m < argc; m++) {
            std::string filename = argv[m];
            if (!FileUtils::is_valid_file_path(filename)) {
                std::stringstream ss;
                ss << "Invalid file path: " << filename;
                ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", ss.str());
                std::cerr << "Error: Invalid file path: " << filename << std::endl;
                return 1;
            }

            if (!FileUtils::is_file_extension_supported(filename, {"obj"})) {
                std::stringstream ss;
                ss << "Unsupported file format: " << filename << ". Expected .obj file.";
                ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", ss.str());
                std::cerr << "Error: Unsupported file format: " << filename << std::endl;
                std::cerr << "Supported formats: .obj" << std::endl;
                return 1;
            }

            if (!FileUtils::file_exists(filename)) {
                std::stringstream ss;
                ss << "File not found: " << filename;
                ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", ss.str());
                std::cerr << "Error: File not found: " << filename << std::endl;
                return 1;
            }

            if (!FileUtils::has_read_permission(filename)) {
                std::stringstream ss;
                ss << "No read permission for file: " << filename;
                ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", ss.str());
                std::cerr << "Error: No read permission for file: " << filename << std::endl;
                return 1;
            }
        }

        constexpr int width  = 800;      // output image size
        constexpr int height = 800;
        constexpr vec3  light{ 1, 1, 1}; // light source
        constexpr vec3    eye{-1, 0, 2}; // camera position
        constexpr vec3 center{ 0, 0, 0}; // camera direction
        constexpr vec3     up{ 0, 1, 0}; // camera up vector

        // 初始化渲染矩阵
        lookat(eye, center, up);                                   // build the ModelView   matrix
        init_perspective(norm(eye-center));                        // build the Perspective matrix
        init_viewport(width/16, height/16, width*7/8, height*7/8); // build the Viewport    matrix
        init_zbuffer(width, height);
        TGAImage framebuffer(width, height, TGAImage::RGB, {177, 195, 209, 255});

        // 渲染超时控制（5分钟）
        std::atomic<bool> stop_rendering(false);
        std::thread timeout_thread(render_timeout, std::ref(stop_rendering), 300);

        try {
            for (int m=1; m<argc && !stop_rendering.load(); m++) {                    // iterate through all input objects
                std::string filename = argv[m];
                ErrorHandler::get_instance().log(ErrorLevel::INFO, "main", "Loading model: " + filename);
                Model model(filename);                       // load the data
                ErrorHandler::get_instance().log(ErrorLevel::INFO, "main", "Model loaded successfully: " + filename);

                PhongShader shader(light, model);
                int total_faces = model.nfaces();
                for (int f=0; f<total_faces && !stop_rendering.load(); f++) {      // iterate through all facets
                    // 每渲染1000个面，检查一次超时
                    if (f % 1000 == 0) {
                        ErrorHandler::get_instance().log(ErrorLevel::DEBUG, "main", "Rendering face " + std::to_string(f) + "/" + std::to_string(total_faces));
                    }

                    Triangle clip = { shader.vertex(f, 0),  // assemble the primitive
                                      shader.vertex(f, 1),
                                      shader.vertex(f, 2) };
                    rasterize(clip, shader, framebuffer);   // rasterize the primitive
                }
            }

            if (stop_rendering.load()) {
                throw RenderTimeoutException("Rendering timed out after 5 minutes");
            }

            // 保存输出图像
            ErrorHandler::get_instance().log(ErrorLevel::INFO, "main", "Saving framebuffer to framebuffer.tga");
            framebuffer.write_tga_file("framebuffer.tga");
            ErrorHandler::get_instance().log(ErrorLevel::INFO, "main", "Rendering completed successfully");

        } catch (const std::exception& e) {
            stop_rendering.store(true);
            timeout_thread.join();
            throw;
        }

        stop_rendering.store(true);
        timeout_thread.join();

    } catch (const RenderTimeoutException& e) {
        ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", e.what());
        std::cerr << "Error: Rendering timed out after 5 minutes" << std::endl;
        return 1;
    } catch (const std::exception& e) {
        ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", e.what());
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        ErrorHandler::get_instance().log(ErrorLevel::FATAL, "main", "Unknown exception occurred");
        std::cerr << "Error: Unknown exception occurred" << std::endl;
        return 1;
    }

    return 0;
}

