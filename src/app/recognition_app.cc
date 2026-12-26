#include "app/recognition_app.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>

#include <opencv2/imgproc.hpp>

#include "audio/audio_notifier.h"
#include "audio/recognition_audio_policy.h"
#include "camera/v4l2_capture.h"
#include "common/app_paths.h"
#include "common/interrupt_signal.h"
#include "common/system_time_sync.h"
#include "database/face_database.h"
#include "face/face_align.h"
#include "face/face_detector_thread.h"
#include "face/face_embedding.h"
#include "face/face_matcher.h"
#include "face/face_model.h"
#include "face/face_tracker.h"
#include "framebuffer/framebuffer.h"
#include "ui/face_ui.h"
#include "ui/freetype_text_renderer.h"

namespace
{
class RecognitionRuntime
{
public:
    /// @brief 创建识别运行时并初始化默认阈值
    /// @return 无
    RecognitionRuntime()
        : match_threshold_(0.45f),
          match_margin_(0.05f),
          have_detection_(false),
          display_fps_(0.f)
    {
    }

    /// @brief 执行参数解析、初始化、识别循环和退出清理
    /// @param argc 命令行参数数量
    /// @param argv 命令行参数数组
    /// @return 程序退出码
    int Run(int argc, char** argv)
    {
        if (!ParseArguments(argc, argv))
            return 1;
        if (!Initialize())
            return 2;
        Loop();
        Shutdown();
        return 0;
    }

private:
    /// @brief 查找可读的音频文件路径
    /// @param filename 音频文件名
    /// @return 可读路径，不存在时返回空字符串
    static std::string ReadableAudioPath(const char* filename)
    {
        std::string path = AppPaths::FindAudio(filename);
        if (access(path.c_str(), R_OK) != 0)
        {
            printf("Warning: %s not found\n", filename);
            return std::string();
        }
        return path;
    }

    /// @brief 从环境变量读取浮点阈值
    /// @param name 环境变量名称
    /// @param fallback 环境变量无效时使用的默认值
    /// @return 解析后的阈值
    static float EnvironmentFloat(const char* name, float fallback)
    {
        const char* value = getenv(name);
        if (value == NULL || value[0] == '\0')
            return fallback;
        char* end = NULL;
        float parsed = strtof(value, &end);
        if (end == value || *end != '\0' || parsed < 0.f || parsed > 1.f)
            return fallback;
        return parsed;
    }

    /// @brief 解析命令行参数和模型配置
    /// @param argc 命令行参数数量
    /// @param argv 命令行参数数组
    /// @return 参数合法返回 true，失败返回 false
    bool ParseArguments(int argc, char** argv)
    {
        if (argc > 2)
        {
            printf("Usage: %s [camera]\n", argv[0]);
            return false;
        }
        camera_device_ = argc == 2 ? argv[1] : "";

        const char* retina_env = getenv("FACE_RETINAFACE_MODEL");
        const char* embedding_env = getenv("FACE_EMBEDDING_MODEL");
        retina_model_ =
            retina_env != NULL && retina_env[0] != '\0'
                ? std::string(retina_env)
                : AppPaths::FindModel("RetinaFace.rknn");
        embedding_model_ =
            embedding_env != NULL && embedding_env[0] != '\0'
                ? std::string(embedding_env)
                : AppPaths::FindModel("mobilefacenet.rknn");
        database_path_ = AppPaths::DatabasePath();
        font_path_ = AppPaths::FindFont("simsun_cn.ttc");
        illegal_audio_path_ =
            ReadableAudioPath("target_illegal.mp3");
        morning_audio_path_ =
            ReadableAudioPath("greeting_morning.mp3");
        afternoon_audio_path_ =
            ReadableAudioPath("greeting_afternoon.mp3");
        evening_audio_path_ =
            ReadableAudioPath("greeting_evening.mp3");
        match_threshold_ =
            EnvironmentFloat("FACE_MATCH_THRESHOLD", 0.45f);
        match_margin_ =
            EnvironmentFloat("FACE_MATCH_MARGIN", 0.05f);
        return true;
    }

    /// @brief 初始化模型、数据库、显示器、摄像头和检测线程
    /// @return 初始化成功返回 true，失败返回 false
    bool Initialize()
    {
        InterruptSignal::Reset();
        InterruptSignal::Install();
        std::string error;
        if (!SystemTimeSync::ConfigureChinaTimeZone(error))
        {
            printf("Warning: timezone setup failed: %s\n",
                   error.c_str());
        }
        if (!SystemTimeSync::SynchronizeFromNfs(
                AppPaths::ExecutableDirectory(), error))
        {
            printf("Warning: system time synchronization failed: %s\n",
                   error.c_str());
        }
        else
        {
            printf("System time synchronized from NFS server\n");
        }
        if (!font_renderer_.Initialize(font_path_, 20, error))
        {
            printf("Chinese font initialization failed: %s\n",
                   error.c_str());
            return false;
        }
        std::string model_id =
            AppPaths::MobileFaceNetModelId(embedding_model_);
        if (!database_.InitializeInteractive(
                database_path_, model_id, error))
        {
            printf("Face database initialization failed: %s\n",
                   error.c_str());
            return false;
        }

        framebuffer_ = FramebufferFactory::openAny();
        if (!framebuffer_)
        {
            printf("No framebuffer device found\n");
            return false;
        }
        display_ = cv::Mat(framebuffer_->height(),
                           framebuffer_->width(), CV_8UC3);
        OverlayRenderer::DrawStatus(
            *framebuffer_, display_,
            "Face recognition", "Initializing models",
            &font_renderer_);

        if (!face_model_.Load(retina_model_, error))
        {
            printf("RetinaFace init failed: %s\n", error.c_str());
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_, "RetinaFace init failed",
                std::string(), &font_renderer_);
            return false;
        }
        if (!face_embedding_.Load(embedding_model_, error))
        {
            printf("MobileFaceNet init failed: %s\n", error.c_str());
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_, "MobileFaceNet init failed",
                std::string(), &font_renderer_);
            return false;
        }

        const char* device =
            camera_device_.empty() ? V4l2UsbCamera::FindUvcDevice()
                                   : camera_device_.c_str();
        if (device == NULL)
        {
            printf("No UVC camera found\n");
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_, "Camera not found",
                "Check USB host mode and /dev/video*",
                &font_renderer_);
            return false;
        }
        camera_device_ = device;
        if (!camera_.Open(camera_device_.c_str(), 640, 480) &&
            !camera_.Open(camera_device_.c_str(), 320, 240))
        {
            printf("Camera open failed: %s\n", camera_device_.c_str());
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_, "Camera open failed",
                camera_device_, &font_renderer_);
            return false;
        }

        if (!detector_.Init(&face_model_,
                            face_model_.Width(),
                            face_model_.Height()) ||
            !detector_.Start())
        {
            printf("Face detector start failed\n");
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_, "Face detector start failed",
                std::string(), &font_renderer_);
            return false;
        }

        printf("Camera ready: %s\n", camera_device_.c_str());
        printf("Face database: %s (%u people)\n",
               database_path_.c_str(),
               (unsigned int)database_.PersonCount());
        printf("Match threshold: %.3f, minimum margin: %.3f\n",
               match_threshold_, match_margin_);
        OverlayRenderer::DrawStatus(
            *framebuffer_, display_,
            "Face recognition", "Press Ctrl+C to stop",
            &font_renderer_);
        return true;
    }

    /// @brief 将识别结果应用到跟踪状态
    /// @param known 是否匹配到已注册人员
    /// @param name 匹配到的人员姓名
    /// @return 无
    void ApplyRecognitionState(bool known, const std::string& name)
    {
        tracker_.ApplyRecognition(known, name);
    }

    /// @brief 根据当前识别状态触发语音通知
    /// @param recognition_event 当前帧是否有新的识别结果
    /// @return 无
    void ProcessAudioState(bool recognition_event)
    {
        RecognitionAudioAction action = audio_policy_.Update(
            tracker_.State(), tracker_.Name(),
            std::chrono::steady_clock::now(),
            RecognitionAudioPolicy::CurrentLocalHour(),
            recognition_event);

        const std::string* path = NULL;
        switch (action)
        {
        case RECOGNITION_AUDIO_ILLEGAL:
            path = &illegal_audio_path_;
            break;
        case RECOGNITION_AUDIO_GREETING_MORNING:
            path = &morning_audio_path_;
            break;
        case RECOGNITION_AUDIO_GREETING_AFTERNOON:
            path = &afternoon_audio_path_;
            break;
        case RECOGNITION_AUDIO_GREETING_EVENING:
            path = &evening_audio_path_;
            break;
        default:
            break;
        }
        if (path != NULL && !path->empty())
            audio_notifier_.Notify(*path);
    }

    /// @brief 运行摄像头采集、检测显示和识别主循环
    /// @return 无
    void Loop()
    {
        std::chrono::steady_clock::time_point last_loop =
            std::chrono::steady_clock::now();
        while (!InterruptSignal::Requested())
        {
            if (!camera_.Read(frame_))
                continue;

            detector_.PutFrame(frame_);

            FaceResult detected;
            if (detector_.GetResult(detected))
            {
                bool fresh =
                    !have_detection_ ||
                    detected.updated_at != last_detection_.updated_at;
                if (fresh)
                {
                    last_detection_ = detected;
                    have_detection_ = true;
                    if (detected.has_face)
                        tracker_.Update(detected.face);
                    else
                        tracker_.MarkMissing();
                }
            }

            DisplayMapping mapping =
                OverlayRenderer::Letterbox(frame_, display_);
            bool recognition_due =
                tracker_.ConsumeRecognitionRequest();
            if (tracker_.HasFace())
            {
                FaceIdentityState state = tracker_.State();
                cv::Scalar color(0, 255, 255);
                std::string label;
                if (state == FACE_IDENTITY_KNOWN)
                {
                    color = cv::Scalar(0, 255, 0);
                    label = tracker_.Name();
                }
                else if (state == FACE_IDENTITY_UNKNOWN)
                {
                    color = cv::Scalar(0, 0, 255);
                    label = "UNKNOWN";
                }
                OverlayRenderer::DrawTrackedFace(
                    display_, tracker_.Face(), mapping, color, label,
                    &font_renderer_);
            }

            std::chrono::steady_clock::time_point now =
                std::chrono::steady_clock::now();
            double elapsed_ms =
                std::chrono::duration<double, std::milli>(
                    now - last_loop).count();
            if (elapsed_ms > 0.0)
            {
                float instant = (float)(1000.0 / elapsed_ms);
                display_fps_ =
                    display_fps_ <= 0.f
                        ? instant
                        : display_fps_ * 0.8f + instant * 0.2f;
            }
            last_loop = now;
            char fps_text[32];
            snprintf(fps_text, sizeof(fps_text),
                     "fps %.1f", display_fps_);
            cv::putText(display_, fps_text, cv::Point(8, 22),
                        cv::FONT_HERSHEY_SIMPLEX, 0.45,
                        cv::Scalar(220, 220, 220), 1);

            framebuffer_->draw(display_);

            bool recognition_event = false;
            if (recognition_due && tracker_.HasFace())
                recognition_event = RecognizeCurrentFace();
            ProcessAudioState(recognition_event);
        }
    }

    /// @brief 对当前跟踪人脸执行对齐、特征提取和匹配
    /// @return 处理完成返回 true，对齐或特征提取失败返回 false
    bool RecognizeCurrentFace()
    {
        if (database_.Empty())
        {
            ApplyRecognitionState(false, std::string());
            return true;
        }

        cv::Mat aligned;
        std::vector<float> embedding;
        std::string error;
        if (!FaceAligner::Align(
                frame_, tracker_.Face().landmarks,
                face_embedding_.Width(), aligned) ||
            !face_embedding_.Extract(aligned, embedding, error))
        {
            tracker_.RecognitionFailed();
            return false;
        }

        FaceMatchResult match = FaceMatcher::Match(
            database_, embedding, match_threshold_, match_margin_);
        ApplyRecognitionState(match.known, match.name);
        return true;
    }

    /// @brief 停止音频通知和检测线程并更新显示状态
    /// @return 无
    void Shutdown()
    {
        if (framebuffer_)
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_,
                "Stopping", "Waiting for detector thread",
                &font_renderer_);
        audio_notifier_.Shutdown();
        if (!detector_.Stop())
        {
            printf("detector thread did not stop; forcing exit\n");
            _exit(2);
        }
        if (framebuffer_)
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_, "Stopped",
                std::string(), &font_renderer_);
        printf("face recognition stopped cleanly\n");
    }

    std::string retina_model_;
    std::string embedding_model_;
    std::string database_path_;
    std::string font_path_;
    std::string camera_device_;
    std::string illegal_audio_path_;
    std::string morning_audio_path_;
    std::string afternoon_audio_path_;
    std::string evening_audio_path_;
    float match_threshold_;
    float match_margin_;

    FaceDatabase database_;
    FaceModel face_model_;
    FaceEmbedding face_embedding_;
    FaceDetectorThread detector_;
    V4l2UsbCamera camera_;
    std::unique_ptr<Framebuffer> framebuffer_;
    cv::Mat display_;
    cv::Mat frame_;
    FreeTypeTextRenderer font_renderer_;
    SingleFaceTracker tracker_;
    RecognitionAudioPolicy audio_policy_;
    AudioNotifier audio_notifier_;
    FaceResult last_detection_;
    bool have_detection_;
    float display_fps_;
};
}

int RecognitionApp::Run(int argc, char** argv)
{
    RecognitionRuntime runtime;
    return runtime.Run(argc, argv);
}
