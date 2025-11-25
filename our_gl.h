#include "tgaimage.h"
#include "geometry.h"
#include <stdexcept>
#include "error_handling.h"

void lookat(const vec3 eye, const vec3 center, const vec3 up);
void init_perspective(const double f);
void init_viewport(const int x, const int y, const int w, const int h);
void init_zbuffer(const int width, const int height);

struct IShader {
    static TGAColor sample2D(const TGAImage &img, const vec2 &uvf) {
        // 确保纹理坐标在[0,1]范围内
        double u = std::clamp(uvf[0], 0.0, 1.0);
        double v = std::clamp(uvf[1], 0.0, 1.0);
        
        int x = static_cast<int>(u * img.width());
        int y = static_cast<int>(v * img.height());
        
        // 确保坐标在图像范围内
        x = std::clamp(x, 0, img.width() - 1);
        y = std::clamp(y, 0, img.height() - 1);
        
        return img.get(x, y);
    }
    virtual std::pair<bool,TGAColor> fragment(const vec3 bar) const = 0;
};

typedef vec4 Triangle[3]; // a triangle primitive is made of three ordered points
void rasterize(const Triangle &clip, const IShader &shader, TGAImage &framebuffer);

