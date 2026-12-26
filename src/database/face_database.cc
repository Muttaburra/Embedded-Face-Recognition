#include "database/face_database.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numeric>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>

const uint8_t kDatabaseMagic[8] = {
    'L', 'F', 'K', 'D', 'B', '0', '0', '1'
};
const uint32_t kDatabaseVersion = 1;
const uint32_t kMaxTemplatesPerPerson = 16;

uint32_t FaceDatabase::Fnv1a32(const uint8_t* data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i)
    {
        hash ^= data[i];
        hash *= 16777619u;
    }
    return hash;
}

void FaceDatabase::AppendU32(std::vector<uint8_t>& out, uint32_t value)
{
    out.push_back((uint8_t)(value & 0xffu));
    out.push_back((uint8_t)((value >> 8) & 0xffu));
    out.push_back((uint8_t)((value >> 16) & 0xffu));
    out.push_back((uint8_t)((value >> 24) & 0xffu));
}

void FaceDatabase::AppendFloat(std::vector<uint8_t>& out, float value)
{
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof(bits));
    AppendU32(out, bits);
}

bool FaceDatabase::ReadU32(const std::vector<uint8_t>& data,
                           size_t& offset,
                           uint32_t& value)
{
    if (offset + 4 > data.size())
        return false;
    value = (uint32_t)data[offset] |
            ((uint32_t)data[offset + 1] << 8) |
            ((uint32_t)data[offset + 2] << 16) |
            ((uint32_t)data[offset + 3] << 24);
    offset += 4;
    return true;
}

bool FaceDatabase::ReadFloat(const std::vector<uint8_t>& data,
                             size_t& offset,
                             float& value)
{
    uint32_t bits = 0;
    if (!ReadU32(data, offset, bits))
        return false;
    memcpy(&value, &bits, sizeof(value));
    return true;
}

bool FaceDatabase::ReadString(const std::vector<uint8_t>& data,
                              size_t& offset,
                              uint32_t length,
                              std::string& value)
{
    if (offset + length > data.size())
        return false;
    value.assign((const char*)&data[offset], length);
    offset += length;
    return true;
}

bool FaceDatabase::CopyFile(const std::string& source,
                            const std::string& destination,
                            std::string& error)
{
    std::ifstream input(source.c_str(), std::ios::binary);
    if (!input)
    {
        error = "failed to open database for backup";
        return false;
    }
    std::ofstream output(destination.c_str(),
                         std::ios::binary | std::ios::trunc);
    if (!output)
    {
        error = "failed to create database backup";
        return false;
    }
    output << input.rdbuf();
    output.flush();
    if (!output)
    {
        error = "failed to write database backup";
        return false;
    }
    return true;
}

std::string FaceDatabase::CorruptBackupPath(const std::string& path)
{
    time_t now = time(NULL);
    struct tm local_time;
    localtime_r(&now, &local_time);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y%m%d-%H%M%S", &local_time);

    std::string base = path + ".corrupt-" + timestamp;
    std::string candidate = base;
    int suffix = 1;
    while (access(candidate.c_str(), F_OK) == 0)
    {
        char number[16];
        snprintf(number, sizeof(number), "-%d", suffix++);
        candidate = base + number;
    }
    return candidate;
}
FaceDatabase::FaceDatabase()
    : feature_dim_(0)
{
}

void FaceDatabase::Reset(const std::string& model_id)
{
    model_id_ = model_id;
    feature_dim_ = 128;
    persons_.clear();
}

size_t FaceDatabase::TemplateCount() const
{
    size_t count = 0;
    for (size_t i = 0; i < persons_.size(); ++i)
        count += persons_[i].embeddings.size();
    return count;
}

namespace
{
const float kMinIdentitySimilarity = 0.50f;
const float kDuplicateSimilarity = 0.95f;

using Embedding = std::vector<float>;

// MobileFaceNet 输出已经过 L2 归一化。
float Similarity(const Embedding& a, const Embedding& b)
{
    return std::inner_product(a.begin(), a.end(), b.begin(), 0.0f);
}

size_t RedundantIndex(const std::vector<Embedding>& templates)
{
    std::vector<float> sums(templates.size(), 0.0f);
    float highest = -2.0f;
    size_t a = 0, b = 1;
    for (size_t i = 0; i < templates.size(); ++i)
    {
        for (size_t j = i + 1; j < templates.size(); ++j)
        {
            const float score = Similarity(templates[i], templates[j]);
            sums[i] += score;
            sums[j] += score;
            if (score > highest)
            {
                highest = score;
                a = i;
                b = j;
            }
        }
    }
    // 最相似的一对中，淘汰平均相似度更高的模板，平局保留较早的模板。
    return sums[a] > sums[b] ? a : b;
}
}

RegisterResult FaceDatabase::AddTemplate(const std::string& name,
                                         const std::vector<float>& embedding)
{
    if (name.empty() || feature_dim_ == 0)
        return RegisterResult::DATABASE_ERROR;
    if (embedding.size() != feature_dim_)
        return RegisterResult::INVALID_FEATURE;
    const float norm_squared = Similarity(embedding, embedding);
    if (!std::isfinite(norm_squared) || std::fabs(norm_squared - 1.0f) > 1e-4f)
        return RegisterResult::INVALID_FEATURE;

    for (FacePerson& person : persons_)
    {
        if (person.name != name)
            continue;

        auto& templates = person.embeddings;
        float best = -1.0f;
        for (const Embedding& old : templates)
            best = std::max(best, Similarity(old, embedding));
        if (best < kMinIdentitySimilarity)
            return RegisterResult::IDENTITY_MISMATCH;
        if (best > kDuplicateSimilarity)
            return RegisterResult::DUPLICATE;

        templates.push_back(embedding);
        if (templates.size() > kMaxTemplatesPerPerson)
        {
            const size_t index = RedundantIndex(templates);
            if (index == templates.size() - 1)
            {
                templates.pop_back();
                return RegisterResult::NOT_RETAINED;
            }
            templates.erase(templates.begin() + index);
        }
        return RegisterResult::SUCCESS;
    }

    FacePerson person;
    person.name = name;
    person.embeddings.push_back(embedding);
    persons_.push_back(person);
    return RegisterResult::SUCCESS;
}

bool FaceDatabase::Save(const std::string& path, std::string& error)
{
    return SaveInternal(path, true, error);
}

bool FaceDatabase::SaveInternal(const std::string& path,
                                bool backup_existing,
                                std::string& error)
{
    if (path.empty() || model_id_.empty() || feature_dim_ == 0)
    {
        error = "invalid face database metadata";
        return false;
    }

    std::vector<uint8_t> bytes;
    bytes.insert(bytes.end(), kDatabaseMagic, kDatabaseMagic + 8);
    AppendU32(bytes, kDatabaseVersion);
    AppendU32(bytes, feature_dim_);
    AppendU32(bytes, (uint32_t)persons_.size());
    AppendU32(bytes, (uint32_t)model_id_.size());
    bytes.insert(bytes.end(), model_id_.begin(), model_id_.end());

    std::set<std::string> names;
    for (size_t i = 0; i < persons_.size(); ++i)
    {
        const FacePerson& person = persons_[i];
        if (person.name.empty() || person.embeddings.empty() ||
            person.embeddings.size() > kMaxTemplatesPerPerson)
        {
            error = "invalid or empty person record: " + person.name;
            return false;
        }
        if (!names.insert(person.name).second)
        {
            error = "duplicate person name: " + person.name;
            return false;
        }
        for (size_t j = 0; j < person.embeddings.size(); ++j)
        {
            if (person.embeddings[j].size() != feature_dim_)
            {
                error = "embedding dimension mismatch for " + person.name;
                return false;
            }
        }

        AppendU32(bytes, (uint32_t)person.name.size());
        AppendU32(bytes, (uint32_t)person.embeddings.size());
        bytes.insert(bytes.end(), person.name.begin(), person.name.end());
        for (size_t j = 0; j < person.embeddings.size(); ++j)
        {
            for (size_t k = 0; k < person.embeddings[j].size(); ++k)
                AppendFloat(bytes, person.embeddings[j][k]);
        }
    }
    AppendU32(bytes, Fnv1a32(bytes.data(), bytes.size()));

    if (backup_existing && access(path.c_str(), F_OK) == 0 &&
        !CopyFile(path, path + ".bak", error))
        return false;

    std::string temporary_path = path + ".tmp";
    {
        std::ofstream output(temporary_path.c_str(),
                             std::ios::binary | std::ios::trunc);
        if (!output)
        {
            error = "failed to open temporary face database";
            return false;
        }
        output.write((const char*)bytes.data(), bytes.size());
        output.flush();
        if (!output)
        {
            error = "failed to write temporary face database";
            remove(temporary_path.c_str());
            return false;
        }
    }
    if (rename(temporary_path.c_str(), path.c_str()) != 0)
    {
        error = "failed to replace face database";
        remove(temporary_path.c_str());
        return false;
    }
    return true;
}

FaceDatabaseLoadStatus FaceDatabase::Load(
    const std::string& path,
    const std::string& expected_model_id,
    std::string& error)
{
    if (access(path.c_str(), F_OK) != 0)
    {
        error = "face database does not exist";
        return FACE_DB_MISSING;
    }
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input)
    {
        error = "face database cannot be opened";
        return FACE_DB_CORRUPT;
    }

    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(input)),
                               std::istreambuf_iterator<char>());
    if (bytes.size() < 12)
    {
        error = "face database is too short";
        return FACE_DB_CORRUPT;
    }
    size_t payload_size = bytes.size() - 4;
    uint32_t stored_checksum = (uint32_t)bytes[payload_size] |
                               ((uint32_t)bytes[payload_size + 1] << 8) |
                               ((uint32_t)bytes[payload_size + 2] << 16) |
                               ((uint32_t)bytes[payload_size + 3] << 24);
    if (Fnv1a32(bytes.data(), payload_size) != stored_checksum)
    {
        error = "face database checksum mismatch";
        return FACE_DB_CORRUPT;
    }
    if (memcmp(bytes.data(), kDatabaseMagic, 8) != 0)
    {
        error = "face database magic mismatch";
        return FACE_DB_CORRUPT;
    }

    size_t offset = 8;
    uint32_t version = 0;
    uint32_t feature_dim = 0;
    uint32_t person_count = 0;
    uint32_t model_id_len = 0;
    if (!ReadU32(bytes, offset, version) ||
        !ReadU32(bytes, offset, feature_dim) ||
        !ReadU32(bytes, offset, person_count) ||
        !ReadU32(bytes, offset, model_id_len))
    {
        error = "face database header is truncated";
        return FACE_DB_CORRUPT;
    }
    if (version != kDatabaseVersion)
    {
        error = "unsupported face database version";
        return FACE_DB_INCOMPATIBLE;
    }
    if (feature_dim == 0 || person_count > 100000 || model_id_len > 4096)
    {
        error = "face database header is invalid";
        return FACE_DB_CORRUPT;
    }

    FaceDatabase parsed;
    parsed.feature_dim_ = feature_dim;
    if (!ReadString(bytes, offset, model_id_len, parsed.model_id_))
    {
        error = "face database model id is truncated";
        return FACE_DB_CORRUPT;
    }
    if (parsed.model_id_ != expected_model_id)
    {
        error = "face database model is incompatible";
        return FACE_DB_INCOMPATIBLE;
    }

    parsed.persons_.resize(person_count);
    for (uint32_t i = 0; i < person_count; ++i)
    {
        uint32_t name_len = 0;
        uint32_t template_count = 0;
        if (!ReadU32(bytes, offset, name_len) ||
            !ReadU32(bytes, offset, template_count) ||
            name_len == 0 || name_len > 16384 ||
            template_count == 0 ||
            template_count > kMaxTemplatesPerPerson)
        {
            error = "face database person record is invalid";
            return FACE_DB_CORRUPT;
        }
        FacePerson& person = parsed.persons_[i];
        if (!ReadString(bytes, offset, name_len, person.name))
        {
            error = "face database name is truncated";
            return FACE_DB_CORRUPT;
        }
        person.embeddings.resize(template_count);
        for (uint32_t j = 0; j < template_count; ++j)
        {
            person.embeddings[j].resize(feature_dim);
            for (uint32_t k = 0; k < feature_dim; ++k)
            {
                if (!ReadFloat(bytes, offset,
                               person.embeddings[j][k]))
                {
                    error = "face database embedding is truncated";
                    return FACE_DB_CORRUPT;
                }
            }
        }
    }
    if (offset != payload_size)
    {
        error = "face database contains trailing data";
        return FACE_DB_CORRUPT;
    }

    model_id_ = parsed.model_id_;
    feature_dim_ = parsed.feature_dim_;
    persons_.swap(parsed.persons_);
    return FACE_DB_OK;
}

bool FaceDatabase::InitializeInteractive(
    const std::string& path,
    const std::string& model_id,
    std::string& error)
{
    Reset(model_id);
    std::string load_error;
    FaceDatabaseLoadStatus status = Load(path, model_id, load_error);
    if (status == FACE_DB_OK)
    {
        printf("Loaded face database: %s (%u people)\n",
               path.c_str(), (unsigned int)PersonCount());
        return true;
    }
    if (status == FACE_DB_MISSING)
    {
        printf("Face database not found, using empty in-memory database: %s\n",
               path.c_str());
        return true;
    }
    if (status == FACE_DB_INCOMPATIBLE)
    {
        error = load_error;
        return false;
    }

    printf("Face database is corrupted: %s\n", load_error.c_str());
    printf("Backup and reset it? [y/N]: ");
    fflush(stdout);
    std::string answer;
    std::getline(std::cin, answer);
    size_t first = answer.find_first_not_of(" \t\r\n");
    size_t last = answer.find_last_not_of(" \t\r\n");
    answer = first == std::string::npos
                 ? std::string()
                 : answer.substr(first, last - first + 1);
    std::transform(answer.begin(), answer.end(), answer.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    if (answer != "y" && answer != "yes")
    {
        error = "face database recovery cancelled";
        return false;
    }

    std::string backup_path = CorruptBackupPath(path);
    if (!CopyFile(path, backup_path, error))
        return false;
    printf("Corrupt database backed up to: %s\n", backup_path.c_str());

    Reset(model_id);
    if (!SaveInternal(path, false, error))
        return false;
    printf("Face database reset to empty.\n");
    return true;
}
