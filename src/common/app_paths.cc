#include "common/app_paths.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include <fstream>
#include <iterator>
#include <vector>

std::string AppPaths::DirectoryName(const std::string& path)
{
    size_t slash = path.find_last_of('/');
    if (slash == std::string::npos)
        return ".";
    if (slash == 0)
        return "/";
    return path.substr(0, slash);
}

bool AppPaths::IsReadableFile(const std::string& path)
{
    return access(path.c_str(), R_OK) == 0;
}

std::string AppPaths::FindInAppDirectories(
    const std::string& directory,
    const std::string& filename)
{
    std::string exe_dir = AppPaths::ExecutableDirectory();
    char cwd[PATH_MAX];
    std::string current_dir =
        getcwd(cwd, sizeof(cwd)) != NULL ? std::string(cwd) : ".";
    std::string candidates[] = {
        exe_dir + "/" + directory + "/" + filename,
        exe_dir + "/../" + directory + "/" + filename,
        current_dir + "/" + directory + "/" + filename
    };
    for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i)
    {
        if (IsReadableFile(candidates[i]))
            return candidates[i];
    }
    return candidates[0];
}

uint64_t AppPaths::Fnv1a64(const uint8_t* data, size_t size)
{
    uint64_t hash = 1469598103934665603ULL;
    for (size_t i = 0; i < size; ++i)
    {
        hash ^= data[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::string AppPaths::ExecutableDirectory()
{
    char path[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (length >= 0)
    {
        path[length] = '\0';
        return DirectoryName(path);
    }

    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) != NULL)
        return std::string(cwd);
    return ".";
}

std::string AppPaths::DatabasePath()
{
    const char* override_path = getenv("FACE_DB_PATH");
    if (override_path != NULL && override_path[0] != '\0')
        return std::string(override_path);
    return ExecutableDirectory() + "/face_db.bin";
}

std::string AppPaths::FindModel(const std::string& filename)
{
    return FindInAppDirectories("model", filename);
}

std::string AppPaths::FindAudio(const std::string& filename)
{
    return FindInAppDirectories("audio", filename);
}

std::string AppPaths::FindFont(const std::string& filename)
{
    const char* override_path = getenv("FACE_FONT_PATH");
    if (override_path != NULL && override_path[0] != '\0' &&
        IsReadableFile(override_path))
    {
        return std::string(override_path);
    }
    return FindInAppDirectories("font", filename);
}

std::string AppPaths::MobileFaceNetModelId(
    const std::string& model_path)
{
    std::ifstream input(model_path.c_str(), std::ios::binary);
    if (!input)
        return "mobilefacenet-rknn-128d";
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(input)),
                              std::istreambuf_iterator<char>());
    uint64_t hash = Fnv1a64(data.data(), data.size());
    char identifier[96];
    snprintf(identifier, sizeof(identifier),
             "mobilefacenet-rknn-128d-%016llx",
             (unsigned long long)hash);
    return identifier;
}
