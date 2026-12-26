#ifndef LUCKFOX_RKNN_FACE_DATABASE_H
#define LUCKFOX_RKNN_FACE_DATABASE_H

#include <stdint.h>

#include <string>
#include <vector>

struct FacePerson
{
    std::string name;
    std::vector<std::vector<float> > embeddings;
};

enum FaceDatabaseLoadStatus
{
    FACE_DB_OK = 0,
    FACE_DB_MISSING,
    FACE_DB_CORRUPT,
    FACE_DB_INCOMPATIBLE
};

enum class RegisterResult
{
    SUCCESS,
    IDENTITY_MISMATCH,
    DUPLICATE,
    NOT_RETAINED,
    INVALID_FEATURE,
    DATABASE_ERROR
};

class FaceDatabase
{
public:
    /// @brief 创建空的人脸数据库对象
    /// @return 无
    FaceDatabase();

    /// @brief 从文件加载人脸数据库
    /// @param path 数据库文件路径
    /// @param expected_model_id 期望的模型标识
    /// @param error 失败时写入错误信息
    /// @return 加载状态
    FaceDatabaseLoadStatus Load(const std::string& path,
                                const std::string& expected_model_id,
                                std::string& error);

    /// @brief 保存人脸数据库
    /// @param path 数据库文件路径
    /// @param error 失败时写入错误信息
    /// @return 保存成功返回 true，失败返回 false
    bool Save(const std::string& path, std::string& error);

    /// @brief 初始化交互式注册数据库
    /// @param path 数据库文件路径
    /// @param model_id 当前模型标识
    /// @param error 失败时写入错误信息
    /// @return 初始化成功返回 true，失败返回 false
    bool InitializeInteractive(const std::string& path,
                               const std::string& model_id,
                               std::string& error);

    /// @brief 添加已归一化的人脸模板，拒绝时保留原有记录
    RegisterResult AddTemplate(const std::string& name,
                               const std::vector<float>& embedding);

    /// @brief 重置数据库并设置模型标识
    /// @param model_id 模型标识
    /// @return 无
    void Reset(const std::string& model_id);

    /// @brief 判断数据库是否为空
    /// @return 为空返回 true，否则返回 false
    bool Empty() const { return persons_.empty(); }

    /// @brief 获取人员数量
    /// @return 人员数量
    size_t PersonCount() const { return persons_.size(); }

    /// @brief 获取全部特征模板数量
    /// @return 模板数量
    size_t TemplateCount() const;

    /// @brief 获取数据库模型标识
    /// @return 模型标识字符串引用
    const std::string& ModelId() const { return model_id_; }

    /// @brief 获取特征维度
    /// @return 特征维度
    uint32_t FeatureDimension() const { return feature_dim_; }

    /// @brief 获取全部人员记录
    /// @return 人员记录数组引用
    const std::vector<FacePerson>& Persons() const { return persons_; }

private:
    /// @brief 计算 32 位 FNV-1a 哈希
    /// @param data 数据指针
    /// @param size 数据长度
    /// @return 32 位哈希值
    static uint32_t Fnv1a32(const uint8_t* data, size_t size);

    /// @brief 向字节缓冲区追加 32 位整数
    /// @param out 输出缓冲区
    /// @param value 待追加整数
    /// @return 无
    static void AppendU32(std::vector<uint8_t>& out, uint32_t value);

    /// @brief 向字节缓冲区追加浮点数
    /// @param out 输出缓冲区
    /// @param value 待追加浮点数
    /// @return 无
    static void AppendFloat(std::vector<uint8_t>& out, float value);

    /// @brief 从字节缓冲区读取 32 位整数
    /// @param data 输入缓冲区
    /// @param offset 当前读取偏移，读取后更新
    /// @param value 输出的整数值
    /// @return 读取成功返回 true，失败返回 false
    static bool ReadU32(const std::vector<uint8_t>& data,
                        size_t& offset,
                        uint32_t& value);

    /// @brief 从字节缓冲区读取浮点数
    /// @param data 输入缓冲区
    /// @param offset 当前读取偏移，读取后更新
    /// @param value 输出的浮点值
    /// @return 读取成功返回 true，失败返回 false
    static bool ReadFloat(const std::vector<uint8_t>& data,
                          size_t& offset,
                          float& value);

    /// @brief 从字节缓冲区读取指定长度字符串
    /// @param data 输入缓冲区
    /// @param offset 当前读取偏移，读取后更新
    /// @param length 字符串字节长度
    /// @param value 输出的字符串
    /// @return 读取成功返回 true，失败返回 false
    static bool ReadString(const std::vector<uint8_t>& data,
                           size_t& offset,
                           uint32_t length,
                           std::string& value);

    /// @brief 复制文件内容
    /// @param source 源文件路径
    /// @param destination 目标文件路径
    /// @param error 失败时写入错误信息
    /// @return 复制成功返回 true，失败返回 false
    static bool CopyFile(const std::string& source,
                         const std::string& destination,
                         std::string& error);

    /// @brief 生成损坏数据库的备份路径
    /// @param path 原始数据库路径
    /// @return 备份文件路径
    static std::string CorruptBackupPath(const std::string& path);

    /// @brief 内部数据库保存实现
    /// @param path 目标文件路径
    /// @param backup_existing 是否备份已有数据库
    /// @param error 失败时写入错误信息
    /// @return 保存成功返回 true，失败返回 false
    bool SaveInternal(const std::string& path,
                      bool backup_existing,
                      std::string& error);

    std::string model_id_;
    uint32_t feature_dim_;
    std::vector<FacePerson> persons_;
};

#endif
