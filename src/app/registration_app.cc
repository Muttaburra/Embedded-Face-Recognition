#include "app/registration_app.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <sys/select.h>
#include <unistd.h>
#include <vector>

#include <opencv2/imgproc.hpp>

#include "audio/audio_notifier.h"
#include "audio/madplayer.h"
#include "camera/v4l2_capture.h"
#include "common/app_paths.h"
#include "common/interrupt_signal.h"
#include "common/utf8_text.h"
#include "database/face_database.h"
#include "face/face_align.h"
#include "face/face_embedding.h"
#include "face/face_model.h"
#include "framebuffer/framebuffer.h"
#include "ui/face_ui.h"
#include "ui/freetype_text_renderer.h"

namespace
{
class RegistrationRuntime
{
public:
    /// @brief 执行参数解析、初始化、注册交互和退出清理
    /// @param argc 命令行参数数量
    /// @param argv 命令行参数数组
    /// @return 程序退出码
    int Run(int argc, char** argv)
    {
        if (!ParseArguments(argc, argv))
            return 1;
        if (!Initialize())
        {
            Shutdown();
            return 2;
        }
        int result = Loop();
        Shutdown();
        return result;
    }

private:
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
        prompt_audio_path_ =
            AppPaths::FindAudio("capture_ready.mp3");
        success_audio_path_ =
            AppPaths::FindAudio("capture_success.mp3");
        return true;
    }

    /// @brief 初始化模型、数据库、显示器、摄像头和字体
    /// @return 初始化成功返回 true，失败返回 false
    bool Initialize()
    {
        InterruptSignal::Reset();
        InterruptSignal::Install();
        std::string error;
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
            "Face registration", "Initializing models",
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
        printf("Camera ready: %s\n", camera_device_.c_str());
        printf("Press Enter to capture. Ctrl+C to stop.\n");
        OverlayRenderer::DrawStatus(
            *framebuffer_, display_,
            "Camera ready", "Press Enter to capture",
            &font_renderer_);
        return true;
    }

    /// @brief 检查标准输入是否已有可读的一行
    /// @return 有可读输入返回 true，否则返回 false
    static bool StdinLineReady()
    {
        fd_set descriptors;
        FD_ZERO(&descriptors);
        FD_SET(STDIN_FILENO, &descriptors);
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 0;
        return select(STDIN_FILENO + 1, &descriptors, NULL, NULL,
                      &timeout) > 0;
    }

    /// @brief 读取并校验用户输入的注册姓名
    /// @param name 输出的合法姓名
    /// @return 读取成功返回 true，取消或失败返回 false
    bool ReadName(std::string& name)
    {
        while (!InterruptSignal::Requested())
        {
            printf("Enter name (letters, digits, or Chinese; "
                   "max 16 characters; case-sensitive): ");
            fflush(stdout);
            std::string line;
            if (!std::getline(std::cin, line))
                return false;
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.erase(line.size() - 1);
            std::string error;
            if (Utf8Text::ValidateName(line, error) &&
                font_renderer_.SupportsText(line, error))
            {
                name = line;
                return true;
            }
            printf("Invalid name: %s\n", error.c_str());
        }
        return false;
    }

    /// @brief 检测当前帧中面积最大的人脸并映射回原图坐标
    /// @param result 输出的最大人脸框
    /// @param error 失败时写入错误信息
    /// @return 检测成功返回 true，失败返回 false
    bool DetectLargestFace(FaceBox& result, std::string& error)
    {
        cv::Mat rgb;
        cv::cvtColor(frame_, rgb, cv::COLOR_BGR2RGB);
        cv::Mat model_input(
            face_model_.Height(), face_model_.Width(), CV_8UC3,
            face_model_.InputData(), face_model_.InputRowStride());
        DisplayMapping mapping =
            OverlayRenderer::Letterbox(rgb, model_input);

        std::vector<FaceBox> faces;
        if (!face_model_.Infer(faces, error))
            return false;
        if (faces.empty())
        {
            error = "no face detected";
            return false;
        }

        size_t best = 0;
        int best_area = 0;
        for (size_t i = 0; i < faces.size(); ++i)
        {
            int area = (faces[i].right - faces[i].left) *
                       (faces[i].bottom - faces[i].top);
            if (area > best_area)
            {
                best = i;
                best_area = area;
            }
        }

        result = faces[best];
        result.left = (int)lroundf(
            (result.left - mapping.pad_x) / mapping.scale);
        result.top = (int)lroundf(
            (result.top - mapping.pad_y) / mapping.scale);
        result.right = (int)lroundf(
            (result.right - mapping.pad_x) / mapping.scale);
        result.bottom = (int)lroundf(
            (result.bottom - mapping.pad_y) / mapping.scale);
        for (int i = 0; i < 5; ++i)
        {
            result.landmarks[i * 2] =
                (result.landmarks[i * 2] - mapping.pad_x) /
                mapping.scale;
            result.landmarks[i * 2 + 1] =
                (result.landmarks[i * 2 + 1] - mapping.pad_y) /
                mapping.scale;
        }
        result.left = std::max(0, std::min(result.left, frame_.cols - 1));
        result.top = std::max(0, std::min(result.top, frame_.rows - 1));
        result.right = std::max(0, std::min(result.right, frame_.cols - 1));
        result.bottom = std::max(0, std::min(result.bottom, frame_.rows - 1));
        if (result.right - result.left < 32 ||
            result.bottom - result.top < 32)
        {
            error = "face is too small";
            return false;
        }
        return true;
    }

    /// @brief 运行等待拍照、输入姓名和保存注册信息的主循环
    /// @return 程序退出码
    int Loop()
    {
        std::string status_line = "Press Enter to capture";
        bool prompt_started = false;
        while (!InterruptSignal::Requested())
        {
            if (!camera_.Read(frame_))
                continue;

            OverlayRenderer::Letterbox(frame_, display_);
            cv::putText(display_, status_line, cv::Point(8, 22),
                        cv::FONT_HERSHEY_SIMPLEX, 0.55,
                        cv::Scalar(0, 255, 255), 1);
            framebuffer_->draw(display_);

            if (!prompt_started)
            {
                prompt_started = true;
                printf("Playing registration prompt\n");
                prompt_audio_.Notify(prompt_audio_path_);
            }

            if (!StdinLineReady())
                continue;
            std::string line;
            if (!std::getline(std::cin, line))
                break;

            cv::Mat captured = frame_.clone();
            FaceBox face;
            std::string error;
            if (!DetectLargestFace(face, error))
            {
                printf("%s. Please try again.\n", error.c_str());
                OverlayRenderer::DrawStatus(
                    *framebuffer_, display_, "No usable face",
                    "Press Enter to capture again",
                    &font_renderer_);
                sleep(1);
                status_line = "Press Enter to capture again";
                continue;
            }

            cv::Mat captured_display(
                display_.rows, display_.cols, CV_8UC3);
            DisplayMapping capture_mapping =
                OverlayRenderer::Letterbox(captured, captured_display);
            OverlayRenderer::DrawTrackedFace(
                captured_display, face, capture_mapping,
                cv::Scalar(0, 255, 255), "Captured",
                &font_renderer_);
            framebuffer_->draw(captured_display);

            cv::Mat aligned;
            std::vector<float> embedding;
            if (!FaceAligner::Align(
                    captured, face.landmarks,
                    face_embedding_.Width(), aligned) ||
                !face_embedding_.Extract(aligned, embedding, error))
            {
                printf("Face feature extraction failed: %s\n",
                       error.c_str());
                OverlayRenderer::DrawStatus(
                    *framebuffer_, display_, "Feature failed",
                    "Press Enter to capture again",
                    &font_renderer_);
                sleep(1);
                continue;
            }

            std::string name;
            if (!ReadName(name))
                break;
            const RegisterResult result = database_.AddTemplate(name, embedding);
            if (result != RegisterResult::SUCCESS)
            {
                const char* reason = "Invalid feature";
                status_line = "Press Enter to capture again";
                if (result == RegisterResult::IDENTITY_MISMATCH)
                {
                    reason = "Identity mismatch";
                    status_line = "Check name and press Enter";
                }
                else if (result == RegisterResult::DUPLICATE ||
                         result == RegisterResult::NOT_RETAINED)
                {
                    reason = result == RegisterResult::DUPLICATE
                        ? "Duplicate face" : "Template not retained";
                    status_line = "Change angle and press Enter";
                }
                else if (result == RegisterResult::DATABASE_ERROR)
                {
                    reason = "Database error";
                    status_line = "Check database and name";
                }
                printf("%s. %s\n", reason, status_line.c_str());
                OverlayRenderer::DrawStatus(
                    *framebuffer_, display_, reason, status_line, &font_renderer_);
                sleep(1);
                if (result == RegisterResult::DATABASE_ERROR)
                    return 1;
                continue;
            }
            if (!database_.Save(database_path_, error))
            {
                printf("Failed to save face database: %s\n", error.c_str());
                OverlayRenderer::DrawStatus(
                    *framebuffer_, display_, "Save failed",
                    database_path_, &font_renderer_);
                sleep(1);
                break;
            }

            printf("Registered: %s\n", name.c_str());
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_, "Registered", name,
                &font_renderer_);
            prompt_audio_.Shutdown();
            if (access(success_audio_path_.c_str(), R_OK) == 0)
            {
                printf("Playing registration success audio\n");
                Madplayer::Instance()->Play(
                    success_audio_path_.c_str());
            }
            sleep(1);
            return 0;
        }
        return InterruptSignal::Requested() ? 130 : 0;
    }

    /// @brief 停止提示音频并更新退出显示状态
    /// @return 无
    void Shutdown()
    {
        prompt_audio_.Shutdown();
        if (InterruptSignal::Requested() && framebuffer_)
        {
            OverlayRenderer::DrawStatus(
                *framebuffer_, display_, "Stopped",
                std::string(), &font_renderer_);
            printf("face registration stopped\n");
        }
    }

    std::string retina_model_;
    std::string embedding_model_;
    std::string database_path_;
    std::string font_path_;
    std::string camera_device_;
    std::string prompt_audio_path_;
    std::string success_audio_path_;

    FaceDatabase database_;
    FaceModel face_model_;
    FaceEmbedding face_embedding_;
    V4l2UsbCamera camera_;
    std::unique_ptr<Framebuffer> framebuffer_;
    cv::Mat display_;
    cv::Mat frame_;
    FreeTypeTextRenderer font_renderer_;
    AudioNotifier prompt_audio_;
};
}

int RegistrationApp::Run(int argc, char** argv)
{
    RegistrationRuntime runtime;
    return runtime.Run(argc, argv);
}
