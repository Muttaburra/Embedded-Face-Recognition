#include <stdio.h>
#include <string.h>

#include <chrono>
#include <fstream>
#include <vector>

#include "audio/recognition_audio_policy.h"
#include "common/utf8_text.h"
#include "database/face_database.h"
#include "face/face_matcher.h"
#include "face/face_tracker.h"

/// @brief 运行数据库、匹配器、跟踪器和音频策略核心测试
/// @return 全部通过返回 0，否则返回 1
int main()
{
    const std::string model_id = "test-mobilefacenet-128d";
    FaceDatabase database;
    database.Reset(model_id);

    std::vector<float> alice_embedding(128, 0.f);
    alice_embedding[0] = 1.f;
    std::vector<float> bob_embedding(128, 0.f);
    bob_embedding[1] = 1.f;
    std::vector<float> zhang_embedding(128, 0.f);
    zhang_embedding[2] = 1.f;
    std::string error;
    if (database.AddTemplate("Alice", alice_embedding) != RegisterResult::SUCCESS ||
        database.AddTemplate("Bob", bob_embedding) != RegisterResult::SUCCESS ||
        database.AddTemplate("张三", zhang_embedding) != RegisterResult::SUCCESS)
    {
        puts("add template failed");
        return 1;
    }

    if (database.AddTemplate("Alice", alice_embedding) != RegisterResult::DUPLICATE ||
        database.AddTemplate("Alice", bob_embedding) != RegisterResult::IDENTITY_MISMATCH ||
        database.TemplateCount() != 3)
    {
        puts("enrollment rejection failed");
        return 1;
    }

    if (!Utf8Text::ValidateName("张Three3", error) ||
        Utf8Text::ValidateName("张 三", error) ||
        Utf8Text::ValidateName("\xF0\x9F\x98\x80", error))
        return 1;
    std::string too_long;
    for (int i = 0; i < 17; ++i)
        too_long += "张";
    if (Utf8Text::ValidateName(too_long, error))
        return 1;

    // Run in a fresh temporary directory as shown in docs/environment.md.
    const char* path = "luckfox_face_core_test.bin";
    for (const char* suffix : {"", ".bak", ".tmp"})
    {
        if (std::ifstream((std::string(path) + suffix).c_str()).good())
        {
            puts("test database already exists, use an empty directory");
            return 1;
        }
    }
    if (!database.Save(path, error))
    {
        printf("save failed: %s\n", error.c_str());
        return 1;
    }
    FaceDatabase loaded;
    if (loaded.Load(path, model_id, error) != FACE_DB_OK ||
        loaded.PersonCount() != 3)
    {
        printf("load failed: %s\n", error.c_str());
        return 1;
    }

    FaceMatchResult match = FaceMatcher::Match(
        loaded, alice_embedding, 0.45f, 0.05f);
    if (!match.known || match.name != "Alice")
        return 1;
    match = FaceMatcher::Match(
        loaded, zhang_embedding, 0.45f, 0.05f);
    if (!match.known || match.name != "张三")
        return 1;

    SingleFaceTracker tracker;
    FaceBox face;
    memset(&face, 0, sizeof(face));
    face.left = 10;
    face.top = 10;
    face.right = 110;
    face.bottom = 110;
    tracker.Update(face);
    if (!tracker.ConsumeRecognitionRequest())
        return 1;
    tracker.ApplyRecognition(true, "张三");
    for (int i = 0; i < 9; ++i)
        tracker.Update(face);
    if (tracker.ConsumeRecognitionRequest())
        return 1;
    tracker.Update(face);
    if (!tracker.ConsumeRecognitionRequest() ||
        tracker.State() != FACE_IDENTITY_KNOWN ||
        tracker.Name() != "张三")
        return 1;
    for (int i = 0; i < 4; ++i)
        tracker.MarkMissing();
    if (tracker.HasFace())
        return 1;

    typedef std::chrono::steady_clock::time_point TestTime;
    typedef std::chrono::milliseconds Milliseconds;
    TestTime base = std::chrono::steady_clock::now();
    RecognitionAudioPolicy audio_policy(1000);

    if (audio_policy.Update(
            FACE_IDENTITY_PENDING, "", base, 9, false) !=
        RECOGNITION_AUDIO_NONE)
        return 1;
    if (audio_policy.Update(
            FACE_IDENTITY_UNKNOWN, "", base, 9, true) !=
        RECOGNITION_AUDIO_NONE)
        return 1;
    if (audio_policy.Update(
            FACE_IDENTITY_KNOWN, "张三", base + Milliseconds(500),
            9, true) != RECOGNITION_AUDIO_GREETING_MORNING)
        return 1;
    if (audio_policy.Update(
            FACE_IDENTITY_KNOWN, "张三", base + Milliseconds(600),
            9, true) != RECOGNITION_AUDIO_NONE)
        return 1;

    audio_policy.Reset();
    audio_policy.Update(FACE_IDENTITY_PENDING, "", base, 13, false);
    if (audio_policy.Update(
            FACE_IDENTITY_UNKNOWN, "", base, 13, true) !=
        RECOGNITION_AUDIO_NONE ||
        audio_policy.Update(
            FACE_IDENTITY_UNKNOWN, "", base + Milliseconds(500),
            13, true) != RECOGNITION_AUDIO_NONE ||
        audio_policy.Update(
            FACE_IDENTITY_UNKNOWN, "", base + Milliseconds(999),
            13, false) != RECOGNITION_AUDIO_NONE ||
        audio_policy.Update(
            FACE_IDENTITY_UNKNOWN, "", base + Milliseconds(1000),
            13, false) != RECOGNITION_AUDIO_ILLEGAL)
        return 1;
    if (audio_policy.Update(
            FACE_IDENTITY_UNKNOWN, "", base + Milliseconds(1500),
            13, true) != RECOGNITION_AUDIO_NONE)
        return 1;

    audio_policy.Reset();
    audio_policy.Update(FACE_IDENTITY_PENDING, "", base, 13, false);
    audio_policy.Update(
        FACE_IDENTITY_UNKNOWN, "", base, 13, true);
    audio_policy.Update(
        FACE_IDENTITY_UNKNOWN, "", base + Milliseconds(500),
        13, true);
    if (audio_policy.Update(
            FACE_IDENTITY_KNOWN, "张三", base + Milliseconds(900),
            13, true) != RECOGNITION_AUDIO_GREETING_AFTERNOON)
        return 1;

    audio_policy.Reset();
    audio_policy.Update(FACE_IDENTITY_PENDING, "", base, 19, false);
    if (audio_policy.Update(
            FACE_IDENTITY_KNOWN, "张三", base, 19, true) !=
        RECOGNITION_AUDIO_GREETING_EVENING)
        return 1;

    audio_policy.Reset();
    audio_policy.Update(FACE_IDENTITY_PENDING, "", base, -1, false);
    if (audio_policy.Update(
            FACE_IDENTITY_KNOWN, "张三", base, -1, true) !=
        RECOGNITION_AUDIO_NONE)
        return 1;

    {
        std::fstream corrupt_file(path,
                                  std::ios::in | std::ios::out |
                                  std::ios::binary);
        char byte = 0;
        corrupt_file.read(&byte, 1);
        byte ^= 0x5a;
        corrupt_file.seekp(0);
        corrupt_file.write(&byte, 1);
    }
    FaceDatabase damaged;
    if (damaged.Load(path, model_id, error) != FACE_DB_CORRUPT)
        return 1;

    remove(path);
    remove((std::string(path) + ".bak").c_str());
    printf("face core tests passed\n");
    return 0;
}
