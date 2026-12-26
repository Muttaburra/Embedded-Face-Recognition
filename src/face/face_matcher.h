#ifndef LUCKFOX_RKNN_FACE_MATCHER_H
#define LUCKFOX_RKNN_FACE_MATCHER_H

#include <string>
#include <vector>

#include "database/face_database.h"

struct FaceMatchResult
{
    bool known;
    std::string name;
    float best_similarity;
    float second_similarity;
    float margin;
};

class FaceMatcher
{
public:
    /// @brief 在数据库中匹配人脸特征
    /// @param database 人脸数据库
    /// @param embedding 当前人脸特征向量
    /// @param threshold 相似度阈值
    /// @param minimum_margin 与第二候选的最小分差
    /// @return 人脸匹配结果
    static FaceMatchResult Match(const FaceDatabase& database,
                                 const std::vector<float>& embedding,
                                 float threshold,
                                 float minimum_margin);

private:
    /// @brief 计算两个向量的余弦相似度
    /// @param a 第一个向量
    /// @param b 第二个向量
    /// @return 余弦相似度
    static float CosineSimilarity(const std::vector<float>& a,
                                  const std::vector<float>& b);
};

#endif
