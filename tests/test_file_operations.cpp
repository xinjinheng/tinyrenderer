#include <gtest/gtest.h>
#include "tgaimage.h"
#include "model.h"
#include "error_handling.h"
#include <fstream>
#include <thread>

// 测试TGA图像读取
TEST(TGAImageTest, ReadTGAFile) {
    // 创建一个简单的TGA文件用于测试
    std::string test_file = "test_image.tga";
    TGAImage img(10, 10, TGAImage::RGB);
    img.set(5, 5, TGAColor(255, 0, 0, 255));
    img.write_tga_file(test_file);
    
    // 测试正常读取
    TGAImage img2;
    EXPECT_NO_THROW(img2.read_tga_file(test_file));
    EXPECT_EQ(img2.width(), 10);
    EXPECT_EQ(img2.height(), 10);
    EXPECT_EQ(img2.get(5, 5), TGAColor(255, 0, 0, 255));
    
    // 测试读取不存在的文件
    EXPECT_THROW(img2.read_tga_file("non_existent_file.tga"), FileOperationException);
    
    // 测试读取损坏的文件
    std::ofstream ofs("corrupted_file.tga", std::ios::binary);
    ofs << "corrupted data";
    ofs.close();
    EXPECT_THROW(img2.read_tga_file("corrupted_file.tga"), FileOperationException);
    
    // 清理测试文件
    std::remove(test_file.c_str());
    std::remove("corrupted_file.tga");
}

// 测试TGA图像写入
TEST(TGAImageTest, WriteTGAFile) {
    // 测试正常写入
    TGAImage img(10, 10, TGAImage::RGB);
    img.set(5, 5, TGAColor(255, 0, 0, 255));
    EXPECT_NO_THROW(img.write_tga_file("test_output.tga"));
    
    // 验证文件是否创建成功
    EXPECT_TRUE(FileUtils::file_exists("test_output.tga"));
    
    // 测试写入只读目录（如果存在的话）
    #ifdef _WIN32
    std::string read_only_dir = "C:\\Windows\\System32\\test.tga";
    #else
    std::string read_only_dir = "/usr/bin/test.tga";
    #endif
    EXPECT_THROW(img.write_tga_file(read_only_dir), FileOperationException);
    
    // 清理测试文件
    std::remove("test_output.tga");
}

// 测试TGA图像读写超时
TEST(TGAImageTest, ReadWriteTimeout) {
    // 创建一个较大的TGA文件用于测试
    const int size = 1000;
    TGAImage img(size, size, TGAImage::RGB);
    for (int i = 0; i < size; i++) {
        for (int j = 0; j < size; j++) {
            img.set(i, j, TGAColor(i % 256, j % 256, (i + j) % 256, 255));
        }
    }
    
    std::string test_file = "large_image.tga";
    EXPECT_NO_THROW(img.write_tga_file(test_file));
    
    // 测试读取超时（应该不会超时）
    TGAImage img2;
    EXPECT_NO_THROW(img2.read_tga_file(test_file));
    
    // 清理测试文件
    std::remove(test_file.c_str());
}

// 测试模型加载
TEST(ModelTest, LoadModel) {
    // 创建一个简单的OBJ文件用于测试
    std::string test_file = "test_model.obj";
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
    
    // 测试正常加载
    EXPECT_NO_THROW(Model model(test_file));
    
    // 测试加载不存在的文件
    EXPECT_THROW(Model model("non_existent_model.obj"), FileOperationException);
    
    // 测试加载损坏的文件
    std::ofstream ofs2("corrupted_model.obj");
    ofs2 << "corrupted data\n";
    ofs2.close();
    EXPECT_THROW(Model model("corrupted_model.obj"), FileOperationException);
    
    // 测试加载具有无效索引的模型
    std::ofstream ofs3("invalid_indices_model.obj");
    ofs3 << "v 0.0 0.0 0.0\n";
    ofs3 << "v 1.0 0.0 0.0\n";
    ofs3 << "v 0.0 1.0 0.0\n";
    ofs3 << "f 1 2 4\n";
    ofs3.close();
    EXPECT_THROW(Model model("invalid_indices_model.obj"), ParameterException);
    
    // 测试加载具有无效UV坐标的模型
    std::ofstream ofs4("invalid_uv_model.obj");
    ofs4 << "v 0.0 0.0 0.0\n";
    ofs4 << "v 1.0 0.0 0.0\n";
    ofs4 << "v 0.0 1.0 0.0\n";
    ofs4 << "vt -0.1 0.0\n";
    ofs4 << "vt 1.0 0.0\n";
    ofs4 << "vt 0.0 1.0\n";
    ofs4 << "f 1/1 2/2 3/3\n";
    ofs4.close();
    EXPECT_THROW(Model model("invalid_uv_model.obj"), ParameterException);
    
    // 清理测试文件
    std::remove(test_file.c_str());
    std::remove("corrupted_model.obj");
    std::remove("invalid_indices_model.obj");
    std::remove("invalid_uv_model.obj");
}

// 测试模型纹理加载
TEST(ModelTest, LoadTextures) {
    // 创建一个简单的OBJ文件和对应的纹理文件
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
    
    // 创建纹理文件
    std::string diffuse_file = "test_texture_model_diffuse.tga";
    TGAImage diffuse_img(10, 10, TGAImage::RGB);
    diffuse_img.set(5, 5, TGAColor(255, 0, 0, 255));
    diffuse_img.write_tga_file(diffuse_file);
    
    // 测试加载带有纹理的模型
    EXPECT_NO_THROW(Model model(model_file));
    
    // 测试纹理加载失败的情况（使用默认纹理）
    std::remove(diffuse_file.c_str());
    EXPECT_NO_THROW(Model model(model_file));
    
    // 清理测试文件
    std::remove(model_file.c_str());
}

// 测试文件操作超时
TEST(FileUtilsTest, FileOperationTimeout) {
    // 创建一个临时文件
    std::string temp_file = "temp_timeout_test.txt";
    std::ofstream ofs(temp_file);
    ofs << "test data";
    ofs.close();
    
    // 测试文件读取超时（应该不会超时）
    bool success = false;
    std::thread t([&]() {
        try {
            std::ifstream ifs(temp_file);
            std::string content;
            ifs >> content;
            success = true;
        } catch (...) {
            success = false;
        }
    });
    
    t.join();
    EXPECT_TRUE(success);
    
    // 清理测试文件
    std::remove(temp_file.c_str());
}

// 测试文件权限
TEST(FileUtilsTest, FilePermissions) {
    // 创建一个临时文件
    std::string temp_file = "temp_permission_test.txt";
    std::ofstream ofs(temp_file);
    ofs << "test data";
    ofs.close();
    
    // 测试文件权限
    EXPECT_TRUE(FileUtils::has_read_permission(temp_file));
    EXPECT_TRUE(FileUtils::has_write_permission(temp_file));
    
    // 修改文件权限为只读（在非Windows平台）
    #ifndef _WIN32
    chmod(temp_file.c_str(), S_IRUSR);
    EXPECT_TRUE(FileUtils::has_read_permission(temp_file));
    EXPECT_FALSE(FileUtils::has_write_permission(temp_file));
    
    // 恢复文件权限
    chmod(temp_file.c_str(), S_IRUSR | S_IWUSR);
    #endif
    
    // 清理测试文件
    std::remove(temp_file.c_str());
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
