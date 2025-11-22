#include <gtest/gtest.h>
#include "our_gl.h"
#include "model.h"
#include "tgaimage.h"
#include "error_handling.h"
#include <atomic>
#include <thread>

// 测试渲染矩阵初始化
TEST(RenderPipelineTest, MatrixInitialization) {
    // 测试lookat矩阵
    vec3 eye(0, 0, 5);
    vec3 center(0, 0, 0);
    vec3 up(0, 1, 0);
    
    lookat(eye, center, up);
    
    // 测试Perspective矩阵
    init_perspective(norm(eye - center));
    
    // 测试Viewport矩阵
    init_viewport(0, 0, 800, 600);
    
    // 测试zbuffer初始化
    init_zbuffer(800, 600);
    EXPECT_EQ(zbuffer.size(), 800 * 600);
}

// 测试光栅化函数
TEST(RenderPipelineTest, Rasterize) {
    // 创建一个简单的着色器
    struct TestShader : IShader {
        virtual vec4 vertex(const int face, const int vert) {
            return vec4(0, 0, 0, 1);
        }
        virtual std::pair<bool, TGAColor> fragment(const vec3 bar) const {
            return {false, TGAColor(255, 0, 0, 255)};
        }
    };
    
    // 创建一个简单的三角形
    Triangle clip = {vec4(-1, -1, 0, 1), vec4(1, -1, 0, 1), vec4(0, 1, 0, 1)};
    
    // 初始化渲染矩阵
    vec3 eye(0, 0, 5);
    vec3 center(0, 0, 0);
    vec3 up(0, 1, 0);
    lookat(eye, center, up);
    init_perspective(norm(eye - center));
    init_viewport(0, 0, 800, 600);
    init_zbuffer(800, 600);
    
    // 创建帧缓冲
    TGAImage framebuffer(800, 600, TGAImage::RGB);
    
    // 测试光栅化
    TestShader shader;
    EXPECT_NO_THROW(rasterize(clip, shader, framebuffer));
    
    // 检查是否有像素被绘制
    bool pixel_drawn = false;
    for (int x = 0; x < 800; x++) {
        for (int y = 0; y < 600; y++) {
            if (framebuffer.get(x, y) != TGAColor(0, 0, 0, 0)) {
                pixel_drawn = true;
                break;
            }
        }
        if (pixel_drawn) break;
    }
    EXPECT_TRUE(pixel_drawn);
}

// 测试退化三角形处理
TEST(RenderPipelineTest, DegenerateTriangle) {
    // 创建一个简单的着色器
    struct TestShader : IShader {
        virtual vec4 vertex(const int face, const int vert) {
            return vec4(0, 0, 0, 1);
        }
        virtual std::pair<bool, TGAColor> fragment(const vec3 bar) const {
            return {false, TGAColor(255, 0, 0, 255)};
        }
    };
    
    // 创建一个退化三角形（面积为0）
    Triangle clip = {vec4(0, 0, 0, 1), vec4(1, 1, 0, 1), vec4(2, 2, 0, 1)};
    
    // 初始化渲染矩阵
    vec3 eye(0, 0, 5);
    vec3 center(0, 0, 0);
    vec3 up(0, 1, 0);
    lookat(eye, center, up);
    init_perspective(norm(eye - center));
    init_viewport(0, 0, 800, 600);
    init_zbuffer(800, 600);
    
    // 创建帧缓冲
    TGAImage framebuffer(800, 600, TGAImage::RGB);
    
    // 测试光栅化退化三角形（应该不会崩溃）
    TestShader shader;
    EXPECT_NO_THROW(rasterize(clip, shader, framebuffer));
}

// 测试透视除法除零处理
TEST(RenderPipelineTest, PerspectiveDivisionByZero) {
    // 创建一个简单的着色器
    struct TestShader : IShader {
        virtual vec4 vertex(const int face, const int vert) {
            return vec4(0, 0, 0, 1);
        }
        virtual std::pair<bool, TGAColor> fragment(const vec3 bar) const {
            return {false, TGAColor(255, 0, 0, 255)};
        }
    };
    
    // 创建一个具有零w分量的三角形
    Triangle clip = {vec4(-1, -1, 0, 0), vec4(1, -1, 0, 1), vec4(0, 1, 0, 1)};
    
    // 初始化渲染矩阵
    vec3 eye(0, 0, 5);
    vec3 center(0, 0, 0);
    vec3 up(0, 1, 0);
    lookat(eye, center, up);
    init_perspective(norm(eye - center));
    init_viewport(0, 0, 800, 600);
    init_zbuffer(800, 600);
    
    // 创建帧缓冲
    TGAImage framebuffer(800, 600, TGAImage::RGB);
    
    // 测试光栅化（应该不会崩溃）
    TestShader shader;
    EXPECT_NO_THROW(rasterize(clip, shader, framebuffer));
}

// 测试渲染超时
TEST(RenderPipelineTest, RenderTimeout) {
    // 创建一个简单的模型
    std::string test_file = "test_timeout_model.obj";
    std::ofstream ofs(test_file);
    
    // 创建一个包含很多面的模型
    ofs << "v 0.0 0.0 0.0\n";
    ofs << "v 1.0 0.0 0.0\n";
    ofs << "v 0.0 1.0 0.0\n";
    ofs << "v 1.0 1.0 0.0\n";
    
    for (int i = 0; i < 10000; i++) {
        ofs << "f 1 2 3\n";
        ofs << "f 2 3 4\n";
    }
    
    ofs.close();
    
    // 初始化渲染矩阵
    vec3 eye(0, 0, 5);
    vec3 center(0, 0, 0);
    vec3 up(0, 1, 0);
    lookat(eye, center, up);
    init_perspective(norm(eye - center));
    init_viewport(0, 0, 800, 600);
    init_zbuffer(800, 600);
    
    // 创建帧缓冲
    TGAImage framebuffer(800, 600, TGAImage::RGB);
    
    // 测试渲染超时
    std::atomic<bool> stop_rendering(false);
    std::thread timeout_thread([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        stop_rendering.store(true);
    });
    
    try {
        Model model(test_file);
        PhongShader shader(vec3(1, 1, 1), model);
        
        for (int f = 0; f < model.nfaces() && !stop_rendering.load(); f++) {
            Triangle clip = { shader.vertex(f, 0), shader.vertex(f, 1), shader.vertex(f, 2) };
            rasterize(clip, shader, framebuffer);
        }
        
        if (stop_rendering.load()) {
            throw RenderTimeoutException("Rendering timed out");
        }
    } catch (const RenderTimeoutException& e) {
        EXPECT_STREQ(e.what(), "Rendering timed out: Rendering timed out");
    }
    
    timeout_thread.join();
    
    // 清理测试文件
    std::remove(test_file.c_str());
}

// 测试模型加载数据完整性
TEST(ModelTest, DataIntegrity) {
    // 创建一个简单的OBJ文件
    std::string test_file = "test_data_integrity.obj";
    std::ofstream ofs(test_file);
    ofs << "v 0.0 0.0 0.0\n";
    ofs << "v 1.0 0.0 0.0\n";
    ofs << "v 0.0 1.0 0.0\n";
    ofs << "vt 0.0 0.0\n";
    ofs << "vt 1.0 0.0\n";
    ofs << "vt 0.0 1.0\n";
    ofs << "vn 0.0 0.0 1.0\n";
    ofs << "vn 0.0 0.0 1.0\n";
    ofs << "vn 0.0 0.0 1.0\n";
    ofs << "f 1/1/1 2/2/2 3/3/3\n";
    ofs.close();
    
    // 测试加载模型
    EXPECT_NO_THROW(Model model(test_file));
    
    // 测试加载具有无效UV坐标的模型
    std::ofstream ofs2("test_invalid_uv.obj");
    ofs2 << "v 0.0 0.0 0.0\n";
    ofs2 << "v 1.0 0.0 0.0\n";
    ofs2 << "v 0.0 1.0 0.0\n";
    ofs2 << "vt -0.1 0.0\n";
    ofs2 << "vt 1.0 0.0\n";
    ofs2 << "vt 0.0 1.0\n";
    ofs2 << "f 1/1 2/2 3/3\n";
    ofs2.close();
    
    EXPECT_THROW(Model model("test_invalid_uv.obj"), ParameterException);
    
    // 测试加载具有无效法向量的模型
    std::ofstream ofs3("test_invalid_normal.obj");
    ofs3 << "v 0.0 0.0 0.0\n";
    ofs3 << "v 1.0 0.0 0.0\n";
    ofs3 << "v 0.0 1.0 0.0\n";
    ofs3 << "vn 0.0 0.0 0.0\n";
    ofs3 << "vn 0.0 0.0 1.0\n";
    ofs3 << "vn 0.0 0.0 1.0\n";
    ofs3 << "f 1//1 2//2 3//3\n";
    ofs3.close();
    
    EXPECT_THROW(Model model("test_invalid_normal.obj"), ParameterException);
    
    // 清理测试文件
    std::remove(test_file.c_str());
    std::remove("test_invalid_uv.obj");
    std::remove("test_invalid_normal.obj");
}

// 测试纹理采样
TEST(RenderPipelineTest, TextureSampling) {
    // 创建一个简单的纹理
    std::string texture_file = "test_texture.tga";
    TGAImage texture(10, 10, TGAImage::RGB);
    texture.set(5, 5, TGAColor(255, 0, 0, 255));
    texture.write_tga_file(texture_file);
    
    // 创建一个简单的模型
    std::string model_file = "test_texture_model.obj";
    std::ofstream ofs(model_file);
    ofs << "v 0.0 0.0 0.0\n";
    ofs << "v 1.0 0.0 0.0\n";
    ofs << "v 0.0 1.0 0.0\n";
    ofs << "vt 0.0 0.0\n";
    ofs << "vt 1.0 0.0\n";
    ofs << "vt 0.0 1.0\n";
    ofs << "f 1/1 2/2 3/3\n";
    ofs.close();
    
    // 测试加载模型和纹理
    EXPECT_NO_THROW(Model model(model_file));
    
    // 测试纹理采样越界
    Model model(model_file);
    EXPECT_NO_THROW(model.diffuse().get(15, 15)); // 应该返回黑色
    
    // 清理测试文件
    std::remove(texture_file.c_str());
    std::remove(model_file.c_str());
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
