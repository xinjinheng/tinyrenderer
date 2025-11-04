#pragma once
#include "geometry.h"
#include "tgaimage.h"

// 光线类
class Ray {
public:
    vec3 origin;    // 原点
    vec3 direction; // 方向
    double wavelength; // 波长，用于色散效应
    double t_min;   // 最小t值
    double t_max;   // 最大t值
    
    Ray(const vec3& o, const vec3& d, double lambda = 550.0, double tmin = 1e-9, double tmax = std::numeric_limits<double>::max())
        : origin(o), direction(normalized(d)), wavelength(lambda), t_min(tmin), t_max(tmax) {}
    
    vec3 at(double t) const {
        return origin + direction * t;
    }
};



// 相交结果结构体
struct HitRecord {
    vec3 p;        // 交点位置
    vec3 normal;   // 法向量
    double t;      // 光线参数
    bool front_face; // 是否是正面相交
    Material* mat; // 材质
    
    // 设置法向量，确保法线方向与光线方向相反
    void set_face_normal(const Ray& r, const vec3& outward_normal) {
        front_face = dot(r.direction, outward_normal) < 0;
        normal = front_face ? outward_normal : -outward_normal;
    }
};

// 可相交物体的基类
class Hittable {
public:
    virtual bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const = 0;
    virtual ~Hittable() = default;
};

// 三角形类
class Triangle : public Hittable {
public:
    vec3 v0, v1, v2; // 三个顶点
    vec3 normal;     // 法向量
    Material* mat;   // 材质
    
    Triangle(const vec3& a, const vec3& b, const vec3& c, Material* m = nullptr)
        : v0(a), v1(b), v2(c), mat(m) {
        normal = normalized(cross(v1 - v0, v2 - v0));
    }
    
    // 光线与三角形相交检测，使用Möller-Trumbore算法
    virtual bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const override {
        const vec3 edge1 = v1 - v0;
        const vec3 edge2 = v2 - v0;
        const vec3 h = cross(r.direction, edge2);
        const double a = dot(edge1, h);
        
        // 光线与平面平行
        if (a > -1e-9 && a < 1e-9)
            return false;
            
        const double f = 1.0 / a;
        const vec3 s = r.origin - v0;
        const double u = f * dot(s, h);
        
        // u不在[0,1]范围内
        if (u < 0.0 || u > 1.0)
            return false;
            
        const vec3 q = cross(s, edge1);
        const double v = f * dot(r.direction, q);
        
        // v不在[0,1]范围内或u+v不在[0,1]范围内
        if (v < 0.0 || u + v > 1.0)
            return false;
            
        const double t = f * dot(edge2, q);
        
        // t不在有效范围内
        if (t < t_min || t > t_max)
            return false;
            
        // 记录相交信息
        rec.t = t;
        rec.p = r.at(t);
        rec.set_face_normal(r, normal);
        rec.mat = mat;
        
        return true;
    }
};

// 球体类（用于测试）
class Sphere : public Hittable {
public:
    vec3 center;
    double radius;
    Material* mat;
    
    Sphere(const vec3& c, double r, Material* m = nullptr)
        : center(c), radius(r), mat(m) {}
    
    virtual bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const override {
        vec3 oc = r.origin - center;
        double a = dot(r.direction, r.direction);
        double half_b = dot(oc, r.direction);
        double c = dot(oc, oc) - radius*radius;
        double discriminant = half_b*half_b - a*c;
        
        if (discriminant < 0)
            return false;
            
        double sqrt_d = sqrt(discriminant);
        
        // 找到最近的有效交点
        double root = (-half_b - sqrt_d) / a;
        if (root < t_min || root > t_max) {
            root = (-half_b + sqrt_d) / a;
            if (root < t_min || root > t_max)
                return false;
        }
        
        rec.t = root;
        rec.p = r.at(root);
        vec3 outward_normal = (rec.p - center) / radius;
        rec.set_face_normal(r, outward_normal);
        rec.mat = mat;
        
        return true;
    }
};

// 轴对齐边界框类
class AABB {
public:
    vec3 min;
    vec3 max;
    
    AABB() : min(std::numeric_limits<double>::max()), max(std::numeric_limits<double>::lowest()) {}
    AABB(const vec3& a, const vec3& b) : min(a), max(b) {}
    
    // 判断光线是否与AABB相交
    bool hit(const Ray& r, double t_min, double t_max) const {
        for (int a = 0; a < 3; a++) {
            double invD = 1.0 / r.direction[a];
            double t0 = (min[a] - r.origin[a]) * invD;
            double t1 = (max[a] - r.origin[a]) * invD;
            if (invD < 0.0)
                std::swap(t0, t1);
            t_min = t0 > t_min ? t0 : t_min;
            t_max = t1 < t_max ? t1 : t_max;
            if (t_max <= t_min)
                return false;
        }
        return true;
    }
    
    // 合并两个AABB
    static AABB merge(const AABB& box1, const AABB& box2) {
        vec3 min( std::min(box1.min.x, box2.min.x),
                  std::min(box1.min.y, box2.min.y),
                  std::min(box1.min.z, box2.min.z) );
        vec3 max( std::max(box1.max.x, box2.max.x),
                  std::max(box1.max.y, box2.max.y),
                  std::max(box1.max.z, box2.max.z) );
        return AABB(min, max);
    }
};

// 物体集合类
class HittableList : public Hittable {
public:
    std::vector<std::shared_ptr<Hittable>> objects;
    
    HittableList() = default;
    HittableList(std::shared_ptr<Hittable> obj) { add(obj); }
    
    void clear() { objects.clear(); }
    void add(std::shared_ptr<Hittable> obj) { objects.push_back(obj); }
    
    virtual bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const override {
        HitRecord temp_rec;
        bool hit_anything = false;
        double closest_so_far = t_max;
        
        for (const auto& obj : objects) {
            if (obj->hit(r, t_min, closest_so_far, temp_rec)) {
                hit_anything = true;
                closest_so_far = temp_rec.t;
                rec = temp_rec;
            }
        }
        
        return hit_anything;
    }
    
    // 计算物体集合的AABB
    AABB bounding_box() const {
        AABB box;
        for (const auto& obj : objects) {
            AABB obj_box = obj->bounding_box();
            box = AABB::merge(box, obj_box);
        }
        return box;
    }
};

// BVH节点类
class BVHNode : public Hittable {
public:
    std::shared_ptr<Hittable> left;
    std::shared_ptr<Hittable> right;
    AABB box;
    
    BVHNode() = default;
    
    // 递归构建BVH树
    BVHNode(const HittableList& list) : BVHNode(list.objects, 0, list.objects.size()) {}
    
    BVHNode(
        const std::vector<std::shared_ptr<Hittable>>& src_objects,
        size_t start,
        size_t end
    ) {
        auto objects = src_objects;
        
        // 随机选择一个轴进行分裂
        int axis = random_int(0, 2);
        auto comparator = (axis == 0) ? box_x_compare
                        : (axis == 1) ? box_y_compare
                                      : box_z_compare;
        
        size_t object_span = end - start;
        
        if (object_span == 1) {
            left = right = objects[start];
        } else if (object_span == 2) {
            if (comparator(objects[start], objects[start+1])) {
                left = objects[start];
                right = objects[start+1];
            } else {
                left = objects[start+1];
                right = objects[start];
            }
        } else {
            // 对物体进行排序
            std::sort(objects.begin() + start, objects.begin() + end, comparator);
            
            // 找到中间点进行分裂
            size_t mid = start + object_span / 2;
            left = std::make_shared<BVHNode>(objects, start, mid);
            right = std::make_shared<BVHNode>(objects, mid, end);
        }
        
        // 计算当前节点的AABB
        AABB left_box = left->bounding_box();
        AABB right_box = right->bounding_box();
        box = AABB::merge(left_box, right_box);
    }
    
    virtual bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const override {
        if (!box.hit(r, t_min, t_max))
            return false;
            
        bool hit_left = left->hit(r, t_min, t_max, rec);
        bool hit_right = right->hit(r, t_min, hit_left ? rec.t : t_max, rec);
        
        return hit_left || hit_right;
    }
    
    virtual AABB bounding_box() const override {
        return box;
    }
    
private:
    // 随机生成器相关函数
    static int random_int(int min, int max) {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<int> dis(min, max);
        return dis(gen);
    }
    
    // 比较函数，用于排序物体
    static bool box_compare(
        const std::shared_ptr<Hittable> a,
        const std::shared_ptr<Hittable> b,
        int axis
    ) {
        return a->bounding_box().min[axis] < b->bounding_box().min[axis];
    }
    
    static bool box_x_compare(
        const std::shared_ptr<Hittable> a,
        const std::shared_ptr<Hittable> b
    ) {
        return box_compare(a, b, 0);
    }
    
    static bool box_y_compare(
        const std::shared_ptr<Hittable> a,
        const std::shared_ptr<Hittable> b
    ) {
        return box_compare(a, b, 1);
    }
    
    static bool box_z_compare(
        const std::shared_ptr<Hittable> a,
        const std::shared_ptr<Hittable> b
    ) {
        return box_compare(a, b, 2);
    }
};

// 可相交物体的基类 - 更新，添加bounding_box方法
class Hittable {
public:
    virtual bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const = 0;
    virtual AABB bounding_box() const = 0;
    virtual ~Hittable() = default;
};

// 三角形类 - 更新，添加bounding_box方法
class Triangle : public Hittable {
public:
    vec3 v0, v1, v2; // 三个顶点
    vec3 normal;     // 法向量
    Material* mat;   // 材质
    
    Triangle(const vec3& a, const vec3& b, const vec3& c, Material* m = nullptr)
        : v0(a), v1(b), v2(c), mat(m) {
        normal = normalized(cross(v1 - v0, v2 - v0));
    }
    
    // 光线与三角形相交检测，使用Möller-Trumbore算法
    virtual bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const override {
        const vec3 edge1 = v1 - v0;
        const vec3 edge2 = v2 - v0;
        const vec3 h = cross(r.direction, edge2);
        const double a = dot(edge1, h);
        
        // 光线与平面平行
        if (a > -1e-9 && a < 1e-9)
            return false;
            
        const double f = 1.0 / a;
        const vec3 s = r.origin - v0;
        const double u = f * dot(s, h);
        
        // u不在[0,1]范围内
        if (u < 0.0 || u > 1.0)
            return false;
            
        const vec3 q = cross(s, edge1);
        const double v = f * dot(r.direction, q);
        
        // v不在[0,1]范围内或u+v不在[0,1]范围内
        if (v < 0.0 || u + v > 1.0)
            return false;
            
        const double t = f * dot(edge2, q);
        
        // t不在有效范围内
        if (t < t_min || t > t_max)
            return false;
            
        // 记录相交信息
        rec.t = t;
        rec.p = r.at(t);
        rec.set_face_normal(r, normal);
        rec.mat = mat;
        
        return true;
    }
    
    virtual AABB bounding_box() const override {
        vec3 min( std::min(v0.x, std::min(v1.x, v2.x)),
                  std::min(v0.y, std::min(v1.y, v2.y)),
                  std::min(v0.z, std::min(v1.z, v2.z)) );
        vec3 max( std::max(v0.x, std::max(v1.x, v2.x)),
                  std::max(v0.y, std::max(v1.y, v2.y)),
                  std::max(v0.z, std::max(v1.z, v2.z)) );
        return AABB(min, max);
    }
};

// 球体类（用于测试）- 更新，添加bounding_box方法
class Sphere : public Hittable {
public:
    vec3 center;
    double radius;
    Material* mat;
    
    Sphere(const vec3& c, double r, Material* m = nullptr)
        : center(c), radius(r), mat(m) {}
    
    virtual bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const override {
        vec3 oc = r.origin - center;
        double a = dot(r.direction, r.direction);
        double half_b = dot(oc, r.direction);
        double c = dot(oc, oc) - radius*radius;
        double discriminant = half_b*half_b - a*c;
        
        if (discriminant < 0)
            return false;
            
        double sqrt_d = sqrt(discriminant);
        
        // 找到最近的有效交点
        double root = (-half_b - sqrt_d) / a;
        if (root < t_min || root > t_max) {
            root = (-half_b + sqrt_d) / a;
            if (root < t_min || root > t_max)
                return false;
        }
        
        rec.t = root;
        rec.p = r.at(root);
        vec3 outward_normal = (rec.p - center) / radius;
        rec.set_face_normal(r, outward_normal);
        rec.mat = mat;
        
        return true;
    }
    
    virtual AABB bounding_box() const override {
        return AABB(center - vec3(radius, radius, radius),
                   center + vec3(radius, radius, radius));
    }
};

// 相机类
class Camera {
public:
    vec3 origin;
    vec3 lower_left_corner;
    vec3 horizontal;
    vec3 vertical;
    vec3 u, v, w;
    double lens_radius;
    
    Camera(
        vec3 lookfrom,
        vec3 lookat,
        vec3 vup,
        double vfov, // 垂直视场角，单位为度
        double aspect_ratio,
        double aperture,
        double focus_dist
    ) {
        double theta = vfov * M_PI / 180;
        double h = tan(theta/2);
        double viewport_height = 2.0 * h;
        double viewport_width = aspect_ratio * viewport_height;
        
        w = normalized(lookfrom - lookat);
        u = normalized(cross(vup, w));
        v = cross(w, u);
        
        origin = lookfrom;
        horizontal = focus_dist * viewport_width * u;
        vertical = focus_dist * viewport_height * v;
        lower_left_corner = origin - horizontal/2 - vertical/2 - focus_dist*w;
        
        lens_radius = aperture / 2;
    }
    
    // 生成光线
    Ray get_ray(double s, double t) const {
        vec3 rd = lens_radius * random_in_unit_disk();
        vec3 offset = u * rd.x + v * rd.y;
        
        return Ray(
            origin + offset,
            lower_left_corner + s*horizontal + t*vertical - origin - offset
        );
    }
    
private:
    // 生成单位圆盘内的随机点
    static vec3 random_in_unit_disk() {
        while (true) {
            vec3 p = vec3(random_double(-1, 1), random_double(-1, 1), 0);
            if (dot(p, p) >= 1)
                continue;
            return p;
        }
    }
    
    // 生成[min, max]范围内的随机双精度浮点数
    static double random_double(double min = 0.0, double max = 1.0) {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_real_distribution<double> dis(min, max);
        return dis(gen);
    }
};

// 光源类
class Light {
public:
    virtual vec3 emitted(const vec3& p, const vec3& direction) const = 0;
    virtual ~Light() = default;
};

// 点光源
class PointLight : public Light {
public:
    vec3 position;
    vec3 color;
    double intensity;
    
    PointLight(const vec3& pos, const vec3& col, double intens = 1.0)
        : position(pos), color(col), intensity(intens) {}
    
    virtual vec3 emitted(const vec3& p, const vec3& direction) const override {
        // 点光源向所有方向均匀发射光线
        return color * intensity;
    }
    
    // 计算点光源到某点的方向和距离
    vec3 direction_to(const vec3& p) const {
        return normalized(position - p);
    }
    
    double distance_to(const vec3& p) const {
        return norm(position - p);
    }
};

// 材质类型枚举
enum class MaterialType {
    DIFFUSE,    // 漫反射
    SPECULAR,   // 镜面反射
    REFRACTIVE, // 折射
    TRANSLUCENT // 半透明（次表面散射近似）
};

// 材质类
class Material {
public:
    MaterialType type;
    vec3 albedo;   // 反照率
    double roughness; // 粗糙度
    double metalness; // 金属度
    double ior;    // 折射率
    double opacity; // 不透明度
    
    Material(MaterialType t = MaterialType::DIFFUSE, const vec3& a = vec3(0.5, 0.5, 0.5), 
             double r = 0.5, double m = 0.0, double i = 1.5, double o = 1.0)
        : type(t), albedo(a), roughness(r), metalness(m), ior(i), opacity(o) {}
    
    // 散射函数
    virtual bool scatter(
        const Ray& r_in,
        const HitRecord& rec,
        vec3& attenuation,
        Ray& scattered,
        double& pdf
    ) const = 0;
    
    // 计算BRDF
    virtual double brdf(const vec3& wo, const vec3& wi, const vec3& n) const = 0;
    
    // 重要性采样
    virtual vec3 sample(const vec3& wo, const vec3& n, double& pdf) const = 0;
    
    // 发光函数
    virtual vec3 emitted(const vec3& p, const vec3& direction) const {
        return vec3(0, 0, 0); // 默认不发光
    }
    
    virtual ~Material() = default;
};

// 漫反射材质
class Lambertian : public Material {
public:
    Lambertian(const vec3& a) : Material(MaterialType::DIFFUSE, a) {}
    
    virtual bool scatter(
        const Ray& r_in,
        const HitRecord& rec,
        vec3& attenuation,
        Ray& scattered,
        double& pdf
    ) const override {
        // 漫反射材质使用余弦加权采样
        vec3 wi = random_in_hemisphere(rec.normal);
        scattered = Ray(rec.p, wi);
        attenuation = albedo;
        pdf = dot(wi, rec.normal) / M_PI;
        return true;
    }
    
    virtual double brdf(const vec3& wo, const vec3& wi, const vec3& n) const override {
        // Lambertian BRDF
        return albedo.x * (1.0 / M_PI); // 假设RGB通道相同
    }
    
    virtual vec3 sample(const vec3& wo, const vec3& n, double& pdf) const override {
        // 余弦加权采样
        vec3 wi = random_in_hemisphere(n);
        pdf = dot(wi, n) / M_PI;
        return wi;
    }
};

// 镜面反射材质
class Metal : public Material {
public:
    Metal(const vec3& a, double f = 0.0) : Material(MaterialType::SPECULAR, a, f) {}
    
    virtual bool scatter(
        const Ray& r_in,
        const HitRecord& rec,
        vec3& attenuation,
        Ray& scattered,
        double& pdf
    ) const override {
        vec3 reflected = reflect(normalized(r_in.direction), rec.normal);
        
        // 加入粗糙度的影响
        if (roughness > 0.0) {
            reflected = normalized(reflected + roughness * random_in_unit_sphere());
            // 计算微表面模型的PDF
            vec3 half_vector = normalized(-r_in.direction + reflected);
            double cos_theta = dot(half_vector, rec.normal);
            double alpha = roughness * roughness;
            double alpha2 = alpha * alpha;
            double denom = (cos_theta * alpha2 + (1 - cos_theta*cos_theta)) * M_PI;
            pdf = alpha2 / denom;
        } else {
            // 完美镜面反射，PDF为0（因为是确定性的）
            pdf = 0.0;
        }
        
        scattered = Ray(rec.p, reflected);
        attenuation = albedo;
        return (dot(scattered.direction, rec.normal) > 0);
    }
    
    virtual double brdf(const vec3& wo, const vec3& wi, const vec3& n) const override {
        // Cook-Torrance BRDF
        vec3 half_vector = normalized(wi - wo);
        double cos_theta_i = dot(wi, n);
        double cos_theta_o = dot(-wo, n);
        double cos_theta_h = dot(half_vector, n);
        
        if (cos_theta_i <= 0 || cos_theta_o <= 0) return 0.0;
        
        // 法线分布函数（GGX）
        double alpha = roughness * roughness;
        double alpha2 = alpha * alpha;
        double cos_theta_h2 = cos_theta_h * cos_theta_h;
        double denom = cos_theta_h2 * alpha2 + (1 - cos_theta_h2);
        double d = alpha2 / (M_PI * denom * denom);
        
        // 几何函数（Smith GGX）
        double g1 = 2 * cos_theta_o / (cos_theta_o + sqrt(alpha2 + (1 - alpha2) * cos_theta_o * cos_theta_o));
        double g2 = 2 * cos_theta_i / (cos_theta_i + sqrt(alpha2 + (1 - alpha2) * cos_theta_i * cos_theta_i));
        double g = g1 * g2;
        
        // 菲涅尔项（Schlick近似）
        double f0 = 0.04 + 0.96 * metalness;
        double f = f0 + (1 - f0) * pow(1 - cos_theta_h, 5);
        
        // Cook-Torrance BRDF
        return (d * g * f) / (4 * cos_theta_o * cos_theta_i + 1e-9);
    }
    
    virtual vec3 sample(const vec3& wo, const vec3& n, double& pdf) const override {
        // 重要性采样GGX分布
        double u1 = random_double();
        double u2 = random_double();
        
        vec3 half_vector = importance_sample_ggx(n, roughness, u1, u2);
        vec3 wi = reflect(wo, half_vector);
        
        if (dot(wi, n) <= 0) {
            pdf = 0.0;
            return vec3(0, 0, 0);
        }
        
        // 计算PDF
        double cos_theta_h = dot(half_vector, n);
        double alpha = roughness * roughness;
        double alpha2 = alpha * alpha;
        double denom = (cos_theta_h * alpha2 + (1 - cos_theta_h*cos_theta_h)) * M_PI;
        double d = alpha2 / denom;
        pdf = d * cos_theta_h / (4 * dot(wi, half_vector));
        
        return wi;
    }
};

// 折射材质（透明材质）
class Dielectric : public Material {
public:
    Dielectric(double index_of_refraction) : Material(MaterialType::REFRACTIVE, vec3(1,1,1), 0, 0, index_of_refraction) {}
    
    virtual bool scatter(
        const Ray& r_in,
        const HitRecord& rec,
        vec3& attenuation,
        Ray& scattered,
        double& pdf
    ) const override {
        attenuation = vec3(1.0, 1.0, 1.0); // 透明材质不吸收光线
        double refraction_ratio = rec.front_face ? (1.0 / ior) : ior;
        
        vec3 unit_direction = normalized(r_in.direction);
        double cos_theta = fmin(dot(-unit_direction, rec.normal), 1.0);
        double sin_theta = sqrt(1.0 - cos_theta*cos_theta);
        
        bool cannot_refract = refraction_ratio * sin_theta > 1.0;
        vec3 direction;
        
        if (cannot_refract || reflectance(cos_theta, refraction_ratio) > random_double())
            direction = reflect(unit_direction, rec.normal);
        else
            direction = refract(unit_direction, rec.normal, refraction_ratio);
            
        scattered = Ray(rec.p, direction);
        pdf = 1.0; // 确定性散射，PDF为1
        return true;
    }
    
    virtual double brdf(const vec3& wo, const vec3& wi, const vec3& n) const override {
        // 透明材质的BRDF比较特殊，这里简化处理
        return 0.0;
    }
    
    virtual vec3 sample(const vec3& wo, const vec3& n, double& pdf) const override {
        // 对于透明材质，采样方向是确定的，这里简化处理
        pdf = 1.0;
        return wo;
    }
    
private:
    // Schlick近似计算反射率
    static double reflectance(double cosine, double ref_idx) {
        double r0 = (1 - ref_idx) / (1 + ref_idx);
        r0 = r0 * r0;
        return r0 + (1 - r0) * pow((1 - cosine), 5);
    }
};

// 半透明材质（次表面散射近似）
class Translucent : public Material {
public:
    Translucent(const vec3& a, double o = 0.5, double sc = 0.1) 
        : Material(MaterialType::TRANSLUCENT, a, 0.1, 0, 1.5, o), scattering_coefficient(sc) {}
    
    virtual bool scatter(
        const Ray& r_in,
        const HitRecord& rec,
        vec3& attenuation,
        Ray& scattered,
        double& pdf
    ) const override {
        // 简单的次表面散射近似：部分反射，部分折射
        double reflect_prob = reflectance(fmin(dot(-normalized(r_in.direction), rec.normal), 1.0), 1.0);
        
        if (random_double() < reflect_prob) {
            // 反射
            vec3 reflected = reflect(normalized(r_in.direction), rec.normal);
            scattered = Ray(rec.p, reflected + 0.1 * random_in_unit_sphere());
            attenuation = albedo * opacity;
            pdf = reflect_prob;
        } else {
            // 折射
            vec3 refracted;
            if (refract(normalized(r_in.direction), rec.normal, rec.front_face ? 1.0/1.5 : 1.5, refracted)) {
                scattered = Ray(rec.p, refracted);
                attenuation = albedo * (1 - opacity);
                pdf = 1 - reflect_prob;
            } else {
                // 无法折射时反射
                vec3 reflected = reflect(normalized(r_in.direction), rec.normal);
                scattered = Ray(rec.p, reflected + 0.1 * random_in_unit_sphere());
                attenuation = albedo * opacity;
                pdf = 1.0;
            }
        }
        
        // 加入次表面散射效果
        if (opacity < 1.0) {
            double scatter_distance = -log(random_double()) / scattering_coefficient;
            vec3 scatter_direction = random_in_hemisphere(rec.normal);
            scattered = Ray(rec.p + scattered.direction * scatter_distance, scatter_direction);
            attenuation *= exp(-scattering_coefficient * scatter_distance);
        }
        
        return true;
    }
    
    virtual double brdf(const vec3& wo, const vec3& wi, const vec3& n) const override {
        // 简单的次表面散射BRDF近似
        return albedo.x * (1.0 / M_PI);
    }
    
    virtual vec3 sample(const vec3& wo, const vec3& n, double& pdf) const override {
        // 余弦加权采样
        vec3 wi = random_in_hemisphere(n);
        pdf = dot(wi, n) / M_PI;
        return wi;
    }
    
private:
    double scattering_coefficient;
    
    // Schlick近似计算反射率
    static double reflectance(double cosine, double ref_idx) {
        double r0 = (1 - ref_idx) / (1 + ref_idx);
        r0 = r0 * r0;
        return r0 + (1 - r0) * pow((1 - cosine), 5);
    }
};

// 发光材质
class Emissive : public Material {
public:
    vec3 emission_color;
    double emission_power;
    
    Emissive(const vec3& ec, double ep) 
        : Material(MaterialType::EMISSIVE, vec3(1,1,1)), 
          emission_color(ec), emission_power(ep) {}
    
    virtual bool scatter(
        const Ray& r_in,
        const HitRecord& rec,
        vec3& attenuation,
        Ray& scattered,
        double& pdf
    ) const override {
        // 发光材质不散射光线
        return false;
    }
    
    virtual double brdf(const vec3& wo, const vec3& wi, const vec3& n) const override {
        // 发光材质的BRDF为0
        return 0.0;
    }
    
    virtual vec3 sample(const vec3& wo, const vec3& n, double& pdf) const override {
        // 发光材质不进行采样
        pdf = 0.0;
        return vec3(0, 0, 0);
    }
    
    virtual vec3 emitted(const vec3& p, const vec3& direction) const override {
        // 只有当光线从表面向外发射时才发光
        return emission_color * emission_power;
    }
};

// 光源采样函数
vec3 sample_light(const std::vector<std::shared_ptr<Light>>& lights, const vec3& p, const vec3& n, double& pdf_light) {
    if (lights.empty()) {
        pdf_light = 0.0;
        return vec3(0, 0, 0);
    }
    
    // 随机选择一个光源
    int light_index = random_int(0, lights.size() - 1);
    auto light = lights[light_index];
    
    // 对于点光源，直接返回光源方向
    if (auto point_light = dynamic_cast<PointLight*>(light.get())) {
        vec3 light_dir = point_light->direction_to(p);
        pdf_light = 1.0 / lights.size(); // 均匀采样光源
        return light_dir;
    }
    
    // 其他光源类型的采样（这里简化处理）
    pdf_light = 0.0;
    return vec3(0, 0, 0);
}

// 多重重要性采样权重函数（平衡启发式）
double balance_heuristic(double pdf1, double pdf2) {
    return pdf1 / (pdf1 + pdf2 + 1e-9);
}

// 多重重要性采样权重函数（幂启发式）
double power_heuristic(double pdf1, double pdf2, double alpha = 2.0) {
    double p1 = pow(pdf1, alpha);
    double p2 = pow(pdf2, alpha);
    return p1 / (p1 + p2 + 1e-9);
}

// 路径追踪核心函数（支持多重重要性采样）
vec3 ray_color(const Ray& r, const Hittable& world, const std::vector<std::shared_ptr<Light>>& lights, int depth, int max_depth = 8) {
    HitRecord rec;
    
    // 如果递归深度超过最大值，返回黑色
    if (depth > max_depth)
        return vec3(0, 0, 0);
        
    // 相交检测
    if (world.hit(r, 1e-9, std::numeric_limits<double>::max(), rec)) {
        // 首先处理发光材质
        vec3 emitted = rec.mat->emitted(rec.p, r.direction);
        if (emitted.x > 0 || emitted.y > 0 || emitted.z > 0) {
            return emitted;
        }
        
        vec3 color = vec3(0, 0, 0);
        
        // 处理直接光照
        if (!lights.empty()) {
            // 方法1：采样BRDF
            double pdf_brdf;
            vec3 wi_brdf = rec.mat->sample(r.direction, rec.normal, pdf_brdf);
            
            if (pdf_brdf > 1e-9) {
                // 检查是否朝向光源
                Ray light_ray(rec.p, wi_brdf);
                HitRecord light_rec;
                
                // 计算光线到光源的最大距离
                double max_t = std::numeric_limits<double>::max();
                
                // 检查是否击中光源
                if (world.hit(light_ray, 1e-9, max_t, light_rec)) {
                    // 计算直接光照贡献
                    double cos_theta = dot(wi_brdf, rec.normal);
                    if (cos_theta > 0) {
                        vec3 emitted = light_rec.mat->emitted(light_rec.p, -wi_brdf);
                        double brdf_val = rec.mat->brdf(r.direction, wi_brdf, rec.normal);
                        
                        // 采样光源以计算其PDF
                        double pdf_light;
                        vec3 wi_light = sample_light(lights, rec.p, rec.normal, pdf_light);
                        
                        // 计算多重重要性采样权重
                        double weight = power_heuristic(pdf_brdf, pdf_light);
                        
                        color += emitted * brdf_val * cos_theta * weight / pdf_brdf;
                    }
                }
            }
            
            // 方法2：采样光源
            double pdf_light;
            vec3 wi_light = sample_light(lights, rec.p, rec.normal, pdf_light);
            
            if (pdf_light > 1e-9) {
                // 检查是否在阴影中
                Ray shadow_ray(rec.p, wi_light);
                HitRecord shadow_rec;
                
                if (world.hit(shadow_ray, 1e-9, std::numeric_limits<double>::max(), shadow_rec)) {
                    // 计算直接光照贡献
                    double cos_theta = dot(wi_light, rec.normal);
                    if (cos_theta > 0) {
                        vec3 emitted = shadow_rec.mat->emitted(shadow_rec.p, -wi_light);
                        double brdf_val = rec.mat->brdf(r.direction, wi_light, rec.normal);
                        
                        // 采样BRDF以计算其PDF
                        double pdf_brdf;
                        vec3 wi_brdf = rec.mat->sample(r.direction, rec.normal, pdf_brdf);
                        
                        // 计算多重重要性采样权重
                        double weight = power_heuristic(pdf_light, pdf_brdf);
                        
                        color += emitted * brdf_val * cos_theta * weight / pdf_light;
                    }
                }
            }
        }
        
        // 处理间接光照（俄罗斯轮盘赌）
        double continue_prob = 0.5;
        if (random_double() < continue_prob) {
            // 重要性采样材质
            double pdf;
            vec3 wi = rec.mat->sample(r.direction, rec.normal, pdf);
            
            if (pdf > 1e-9) {
                Ray scattered(rec.p, wi);
                double brdf_val = rec.mat->brdf(r.direction, wi, rec.normal);
                double cos_theta = dot(wi, rec.normal);
                
                if (cos_theta > 0) {
                    vec3 indirect_color = ray_color(scattered, world, lights, depth+1, max_depth);
                    color += indirect_color * brdf_val * cos_theta / (pdf * continue_prob);
                }
            }
        }
        
        return color;
    }
    
    // 背景色
    vec3 unit_direction = normalized(r.direction);
    double t = 0.5 * (unit_direction.y + 1.0);
    return (1.0 - t) * vec3(1.0, 1.0, 1.0) + t * vec3(0.5, 0.7, 1.0);
}



// 多线程渲染器
class Renderer {
public:
    Renderer(int width, int height, int samples_per_pixel = 16, int max_depth = 8)
        : width(width), height(height), samples_per_pixel(samples_per_pixel), max_depth(max_depth) {}
    
    // 渲染函数
    void render(const Camera& cam, const Hittable& world, const std::vector<std::shared_ptr<Light>>& lights, TGAImage& image) {
        image = TGAImage(width, height, TGAImage::RGB);
        
        // 多线程渲染
#pragma omp parallel for schedule(dynamic, 1)
        for (int y = 0; y < height; y++) {
            std::cerr << "Scanlines remaining: " << (height - y) << ' ' << std::flush;
            for (int x = 0; x < width; x++) {
                vec3 color(0, 0, 0);
                
                // 超采样
                for (int s = 0; s < samples_per_pixel; s++) {
                    double u = (x + random_double()) / width;
                    double v = (y + random_double()) / height;
                    Ray r = cam.get_ray(u, v);
                    color += ray_color(r, world, lights, 0, max_depth);
                }
                
                // 求平均并Gamma校正
                color /= samples_per_pixel;
                color = vec3(sqrt(color.x), sqrt(color.y), sqrt(color.z));
                
                // 转换为RGB值
                int ir = static_cast<int>(255.999 * color.x);
                int ig = static_cast<int>(255.999 * color.y);
                int ib = static_cast<int>(255.999 * color.z);
                
                image.set(x, height - 1 - y, TGAColor(ir, ig, ib, 255));
            }
        }
        
        std::cerr << "\nDone.\n";
    }
    
private:
    int width;
    int height;
    int samples_per_pixel;
    int max_depth;
};

// 随机生成器相关函数
inline double random_double(double min = 0.0, double max = 1.0) {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_real_distribution<double> dis(min, max);
    return dis(gen);
}

inline vec3 random_vec3(double min = 0.0, double max = 1.0) {
    return vec3(random_double(min, max), random_double(min, max), random_double(min, max));
}

inline vec3 random_in_unit_sphere() {
    while (true) {
        vec3 p = random_vec3(-1, 1);
        if (dot(p, p) >= 1)
            continue;
        return p;
    }
}

inline vec3 random_unit_vector() {
    return normalized(random_in_unit_sphere());
}

inline vec3 random_in_hemisphere(const vec3& normal) {
    vec3 in_unit_sphere = random_in_unit_sphere();
    if (dot(in_unit_sphere, normal) > 0.0) // 与法线同方向
        return in_unit_sphere;
    else
        return -in_unit_sphere;
}

// 反射函数
inline vec3 reflect(const vec3& v, const vec3& n) {
    return v - 2 * dot(v, n) * n;
}

// 折射函数
inline bool refract(const vec3& v, const vec3& n, double ni_over_nt, vec3& refracted) {
    vec3 uv = normalized(v);
    double dt = dot(uv, n);
    double discriminant = 1.0 - ni_over_nt * ni_over_nt * (1 - dt * dt);
    if (discriminant > 0) {
        refracted = ni_over_nt * (uv - n * dt) - n * sqrt(discriminant);
        return true;
    }
    else
        return false;
}

// 粗糙度相关函数
inline vec3 importance_sample_ggx(const vec3& n, double alpha, double u1, double u2) {
    // GGX/Trowbridge-Reitz 重要性采样
    double phi = 2 * M_PI * u1;
    double cos_theta = sqrt((1 - u2) / (1 + (alpha*alpha - 1) * u2));
    double sin_theta = sqrt(1 - cos_theta*cos_theta);
    
    // 从球坐标转换到笛卡尔坐标
    vec3 H;
    H.x = sin_theta * cos(phi);
    H.y = sin_theta * sin(phi);
    H.z = cos_theta;
    
    // 对齐到法线方向
    vec3 up = abs(n.z) < 0.999 ? vec3(0, 0, 1) : vec3(1, 0, 0);
    vec3 tangent = normalized(cross(up, n));
    vec3 bitangent = cross(n, tangent);
    
    return tangent * H.x + bitangent * H.y + n * H.z;
}

