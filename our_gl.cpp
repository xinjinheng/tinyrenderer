#include <algorithm>
#include <stdexcept>
#include "our_gl.h"
#include "error_handling.h"

mat<4,4> ModelView, Viewport, Perspective; // "OpenGL" state matrices
std::vector<double> zbuffer;               // depth buffer

void lookat(const vec3 eye, const vec3 center, const vec3 up) {
    vec3 n = normalized(eye-center);
    vec3 l = normalized(cross(up,n));
    vec3 m = normalized(cross(n, l));
    ModelView = mat<4,4>{{{l.x,l.y,l.z,0}, {m.x,m.y,m.z,0}, {n.x,n.y,n.z,0}, {0,0,0,1}}} *
                mat<4,4>{{{1,0,0,-center.x}, {0,1,0,-center.y}, {0,0,1,-center.z}, {0,0,0,1}}};
}

void init_perspective(const double f) {
    Perspective = {{{1,0,0,0}, {0,1,0,0}, {0,0,1,0}, {0,0, -1/f,1}}};
}

void init_viewport(const int x, const int y, const int w, const int h) {
    Viewport = {{{w/2., 0, 0, x+w/2.}, {0, h/2., 0, y+h/2.}, {0,0,1,0}, {0,0,0,1}}};
}

void init_zbuffer(const int width, const int height) {
    if (width <= 0 || height <= 0) {
        Logger::get_instance().error(ModuleName::RENDERING, "无效的Z缓冲尺寸: " + std::to_string(width) + "x" + std::to_string(height));
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::RENDERING, "无效的Z缓冲尺寸");
    }
    
    try {
        zbuffer = std::vector(width * height, -1000.);
        Logger::get_instance().info(ModuleName::RENDERING, "Z缓冲初始化成功: " + std::to_string(width) + "x" + std::to_string(height));
    } catch (const std::bad_alloc& e) {
        Logger::get_instance().error(ModuleName::RENDERING, "Z缓冲内存分配失败: " + std::string(e.what()));
        throw TinyRendererException(ErrorLevel::ERROR, ModuleName::RENDERING, "Z缓冲内存分配失败: " + std::string(e.what()));
    }
}

void rasterize(const Triangle &clip, const IShader &shader, TGAImage &framebuffer) {
    try {
        // 检查透视除法中的除零风险
        for (int i = 0; i < 3; i++) {
            if (std::abs(clip[i].w) < 1e-6) {
                Logger::get_instance().warn(ModuleName::RENDERING, "透视除法接近零, 跳过三角形");
                return;
            }
        }
        
        // 计算归一化设备坐标
        vec4 ndc[3] = { clip[0] / clip[0].w, clip[1] / clip[1].w, clip[2] / clip[2].w };
        
        // 计算屏幕坐标
        vec2 screen[3] = { (Viewport * ndc[0]).xy(), (Viewport * ndc[1]).xy(), (Viewport * ndc[2]).xy() };
        
        // 检查三角形是否退化（面积为0）
        mat<3,3> ABC = {{ {screen[0].x, screen[0].y, 1.}, {screen[1].x, screen[1].y, 1.}, {screen[2].x, screen[2].y, 1.} }};
        double area = ABC.det();
        if (std::abs(area) < 1e-3) {
            Logger::get_instance().warn(ModuleName::RENDERING, "退化三角形, 跳过渲染");
            return;
        }
        
        // 计算包围盒
        auto [bbminx, bbmaxx] = std::minmax({screen[0].x, screen[1].x, screen[2].x});
        auto [bbminy, bbmaxy] = std::minmax({screen[0].y, screen[1].y, screen[2].y});
        
        // 裁剪包围盒到屏幕范围
        int xmin = std::max<int>(static_cast<int>(std::floor(bbminx)), 0);
        int xmax = std::min<int>(static_cast<int>(std::ceil(bbmaxx)), framebuffer.width() - 1);
        int ymin = std::max<int>(static_cast<int>(std::floor(bbminy)), 0);
        int ymax = std::min<int>(static_cast<int>(std::ceil(bbmaxy)), framebuffer.height() - 1);
        
        // 检查包围盒是否有效
        if (xmin > xmax || ymin > ymax) {
            Logger::get_instance().warn(ModuleName::RENDERING, "三角形包围盒超出屏幕范围, 跳过渲染");
            return;
        }
        
        // 检查Z缓冲是否已初始化
        if (zbuffer.empty()) {
            Logger::get_instance().error(ModuleName::RENDERING, "Z缓冲未初始化");
            throw TinyRendererException(ErrorLevel::ERROR, ModuleName::RENDERING, "Z缓冲未初始化");
        }
        
        // 光栅化三角形
#pragma omp parallel for
        for (int x = xmin; x <= xmax; x++) {
            for (int y = ymin; y <= ymax; y++) {
                // 计算重心坐标
                vec3 bc_screen = ABC.invert_transpose() * vec3{static_cast<double>(x), static_cast<double>(y), 1.};
                
                // 检查重心坐标是否有效
                if (bc_screen.x < -1e-3 || bc_screen.y < -1e-3 || bc_screen.z < -1e-3) {
                    continue;
                }
                
                // 计算裁剪空间重心坐标
                vec3 bc_clip = { bc_screen.x / clip[0].w, bc_screen.y / clip[1].w, bc_screen.z / clip[2].w };
                bc_clip = bc_clip / (bc_clip.x + bc_clip.y + bc_clip.z);
                
                // 插值深度值
                double z = bc_screen * vec3{ ndc[0].z, ndc[1].z, ndc[2].z };
                
                // 检查Z缓冲索引是否有效
                int index = x + y * framebuffer.width();
                if (index < 0 || index >= static_cast<int>(zbuffer.size())) {
                    Logger::get_instance().warn(ModuleName::RENDERING, "Z缓冲索引超出范围: " + std::to_string(index));
                    continue;
                }
                
                // 深度测试
                if (z <= zbuffer[index]) {
                    continue;
                }
                
                // 调用片段着色器
                auto [discard, color] = shader.fragment(bc_clip);
                if (discard) {
                    continue;
                }
                
                // 更新Z缓冲和帧缓冲
                zbuffer[index] = z;
                framebuffer.set(x, y, color);
            }
        }
        
    } catch (const std::exception& e) {
        Logger::get_instance().error(ModuleName::RENDERING, "光栅化异常: " + std::string(e.what()));
        // 不抛出异常，继续渲染其他三角形
    }
}

