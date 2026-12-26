#include "ui/freetype_text_renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <opencv2/imgproc.hpp>

#include "common/utf8_text.h"

namespace
{
const int kOutlinePadding = 2;
const size_t kMaxCachedSurfaces = 64;
}

struct FreeTypeTextRenderer::Impl
{
    struct Surface
    {
        cv::Mat image;
        cv::Mat alpha;
    };

    struct Geometry
    {
        int min_x;
        int min_y;
        cv::Size size;
    };

    FT_Library library;
    FT_Face face;
    int pixel_size;
    std::map<std::string, cv::Size> measurements;
    std::map<std::string, Surface> surfaces;

    /// @brief 初始化 FreeType 内部状态
    /// @return 无
    Impl()
        : library(NULL),
          face(NULL),
          pixel_size(0)
    {
    }

    /// @brief 计算文本字形边界和渲染尺寸
    /// @param text UTF-8 文本
    /// @param geometry 输出的几何信息
    /// @return 计算成功返回 true，失败返回 false
    bool ComputeGeometry(const std::string& text, Geometry& geometry) const
    {
        if (face == NULL || text.empty())
            return false;

        int pen_x = 0;
        int min_x = 0;
        int max_x = 0;
        int min_y = 0;
        int line_height = pixel_size;
        if (face->size != NULL)
        {
            int ascender = (int)((face->size->metrics.ascender + 63) >> 6);
            int descender = (int)(face->size->metrics.descender >> 6);
            if (ascender <= 0)
                ascender = pixel_size;
            line_height = std::max(1, ascender - descender);
        }
        int max_y = line_height;

        size_t offset = 0;
        FT_UInt previous = 0;
        while (offset < text.size())
        {
            uint32_t code_point = 0;
            if (!Utf8Text::NextCodePoint(text, offset, code_point))
                return false;

            FT_UInt glyph_index = FT_Get_Char_Index(face, code_point);
            if (glyph_index == 0)
                return false;
            if (previous != 0 && FT_HAS_KERNING(face))
            {
                FT_Vector kerning;
                if (FT_Get_Kerning(face, previous,
                                   glyph_index,
                                   FT_KERNING_DEFAULT, &kerning) == 0)
                {
                    pen_x += (int)((kerning.x + 32) >> 6);
                }
            }
            if (FT_Load_Char(face, code_point,
                             FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL) != 0)
            {
                return false;
            }

            FT_GlyphSlot glyph = face->glyph;
            int glyph_left = pen_x + glyph->bitmap_left;
            int glyph_right = glyph_left + (int)glyph->bitmap.width;
            int glyph_top = -glyph->bitmap_top;
            int glyph_bottom = glyph_top + (int)glyph->bitmap.rows;
            min_x = std::min(min_x, glyph_left);
            max_x = std::max(max_x, glyph_right);
            min_y = std::min(min_y, glyph_top);
            max_y = std::max(max_y, glyph_bottom);

            pen_x += (int)((glyph->advance.x + 32) >> 6);
            max_x = std::max(max_x, pen_x);
            previous = glyph_index;
        }

        geometry.min_x = min_x;
        geometry.min_y = min_y;
        geometry.size.width =
            std::max(1, max_x - min_x + kOutlinePadding * 2);
        geometry.size.height =
            std::max(1, max_y - min_y + kOutlinePadding * 2);
        return true;
    }

    /// @brief 生成并缓存带描边的文本纹理
    /// @param text UTF-8 文本
    /// @param color 文本颜色
    /// @param key 缓存键
    /// @param surface 输出的文本纹理
    /// @return 生成成功返回 true，失败返回 false
    bool BuildSurface(const std::string& text,
                      const cv::Scalar& color,
                      const std::string& key,
                      Surface& surface)
    {
        Geometry geometry;
        if (!ComputeGeometry(text, geometry))
            return false;

        cv::Mat glyphs(geometry.size, CV_8UC1, cv::Scalar(0));
        int pen_x = 0;
        size_t offset = 0;
        FT_UInt previous = 0;
        while (offset < text.size())
        {
            uint32_t code_point = 0;
            if (!Utf8Text::NextCodePoint(text, offset, code_point))
                return false;

            FT_UInt glyph_index = FT_Get_Char_Index(face, code_point);
            if (glyph_index == 0)
                return false;
            if (previous != 0 && FT_HAS_KERNING(face))
            {
                FT_Vector kerning;
                if (FT_Get_Kerning(face, previous,
                                   glyph_index,
                                   FT_KERNING_DEFAULT, &kerning) == 0)
                {
                    pen_x += (int)((kerning.x + 32) >> 6);
                }
            }
            if (FT_Load_Char(face, code_point,
                             FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL) != 0)
            {
                return false;
            }

            FT_GlyphSlot glyph = face->glyph;
            FT_Bitmap& bitmap = glyph->bitmap;
            int draw_x = pen_x + glyph->bitmap_left - geometry.min_x +
                         kOutlinePadding;
            int draw_y = -glyph->bitmap_top - geometry.min_y +
                         kOutlinePadding;
            for (unsigned int row = 0; row < bitmap.rows; ++row)
            {
                int canvas_y = draw_y + (int)row;
                if (canvas_y < 0 || canvas_y >= glyphs.rows)
                    continue;

                const unsigned char* source =
                    bitmap.buffer + (int)row * bitmap.pitch;
                unsigned char* destination = glyphs.ptr(canvas_y);
                for (unsigned int col = 0; col < bitmap.width; ++col)
                {
                    int canvas_x = draw_x + (int)col;
                    if (canvas_x < 0 || canvas_x >= glyphs.cols)
                        continue;

                    unsigned char coverage = 0;
                    if (bitmap.pixel_mode == FT_PIXEL_MODE_GRAY)
                    {
                        coverage = source[col];
                    }
                    else if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO)
                    {
                        unsigned char bits = source[col / 8];
                        coverage = (bits & (0x80 >> (col % 8))) ? 255 : 0;
                    }
                    destination[canvas_x] =
                        std::max(destination[canvas_x], coverage);
                }
            }

            pen_x += (int)((glyph->advance.x + 32) >> 6);
            previous = glyph_index;
        }

        cv::Mat outline;
        cv::Mat kernel = cv::getStructuringElement(
            cv::MORPH_RECT, cv::Size(3, 3));
        cv::dilate(glyphs, outline, kernel);

        int blue = std::max(0, std::min(255, (int)std::lround(color[0])));
        int green = std::max(0, std::min(255, (int)std::lround(color[1])));
        int red = std::max(0, std::min(255, (int)std::lround(color[2])));
        surface.image.create(geometry.size, CV_8UC3);
        surface.alpha.create(geometry.size, CV_8UC1);
        for (int y = 0; y < geometry.size.height; ++y)
        {
            const unsigned char* glyph_row = glyphs.ptr(y);
            const unsigned char* outline_row = outline.ptr(y);
            unsigned char* image_row = surface.image.ptr(y);
            unsigned char* alpha_row = surface.alpha.ptr(y);
            for (int x = 0; x < geometry.size.width; ++x)
            {
                if (glyph_row[x] != 0)
                {
                    image_row[x * 3 + 0] = (unsigned char)blue;
                    image_row[x * 3 + 1] = (unsigned char)green;
                    image_row[x * 3 + 2] = (unsigned char)red;
                    alpha_row[x] = glyph_row[x];
                }
                else if (outline_row[x] != 0)
                {
                    image_row[x * 3 + 0] = 0;
                    image_row[x * 3 + 1] = 0;
                    image_row[x * 3 + 2] = 0;
                    alpha_row[x] = 255;
                }
                else
                {
                    image_row[x * 3 + 0] = 0;
                    image_row[x * 3 + 1] = 0;
                    image_row[x * 3 + 2] = 0;
                    alpha_row[x] = 0;
                }
            }
        }

        surface.image.copyTo(surfaces[key].image);
        surface.alpha.copyTo(surfaces[key].alpha);
        return true;
    }

    /// @brief 生成文本和颜色对应的缓存键
    /// @param text UTF-8 文本
    /// @param color 文本颜色
    /// @return 缓存键字符串
    static std::string SurfaceKey(const std::string& text,
                                  const cv::Scalar& color)
    {
        char suffix[32];
        snprintf(suffix, sizeof(suffix), "\n#%d,%d,%d",
                 (int)std::lround(color[0]),
                 (int)std::lround(color[1]),
                 (int)std::lround(color[2]));
        return text + suffix;
    }

    /// @brief 清空字形缓存并释放 FreeType 资源
    /// @return 无
    void ReleaseFont()
    {
        measurements.clear();
        surfaces.clear();
        if (face != NULL)
        {
            FT_Done_Face(face);
            face = NULL;
        }
        if (library != NULL)
        {
            FT_Done_FreeType(library);
            library = NULL;
        }
        pixel_size = 0;
    }
};

FreeTypeTextRenderer::FreeTypeTextRenderer()
    : impl_(new Impl)
{
}

FreeTypeTextRenderer::~FreeTypeTextRenderer()
{
    Release();
    delete impl_;
}

bool FreeTypeTextRenderer::Initialize(const std::string& font_path,
                                      int pixel_size,
                                      std::string& error)
{
    Release();
    if (font_path.empty() || pixel_size <= 0)
    {
        error = "invalid font path or pixel size";
        return false;
    }

    if (FT_Init_FreeType(&impl_->library) != 0)
    {
        error = "FreeType initialization failed";
        return false;
    }
    if (FT_New_Face(impl_->library, font_path.c_str(), 0,
                    &impl_->face) != 0)
    {
        error = "failed to load font: " + font_path;
        Release();
        return false;
    }
    if (FT_Select_Charmap(impl_->face, FT_ENCODING_UNICODE) != 0)
    {
        error = "font has no Unicode character map";
        Release();
        return false;
    }
    if (FT_Set_Pixel_Sizes(impl_->face, 0, (FT_UInt)pixel_size) != 0)
    {
        error = "failed to set font pixel size";
        Release();
        return false;
    }

    impl_->pixel_size = pixel_size;
    error.clear();
    return true;
}

void FreeTypeTextRenderer::Release()
{
    impl_->ReleaseFont();
}

bool FreeTypeTextRenderer::IsInitialized() const
{
    return impl_->library != NULL && impl_->face != NULL;
}

bool FreeTypeTextRenderer::SupportsText(const std::string& text,
                                        std::string& error) const
{
    if (!IsInitialized())
    {
        error = "font renderer is not initialized";
        return false;
    }

    size_t offset = 0;
    while (offset < text.size())
    {
        uint32_t code_point = 0;
        if (!Utf8Text::NextCodePoint(text, offset, code_point))
        {
            error = "text is not valid UTF-8";
            return false;
        }
        if (FT_Get_Char_Index(impl_->face, code_point) == 0)
        {
            char message[96];
            snprintf(message, sizeof(message),
                     "font does not contain U+%04X", (unsigned int)code_point);
            error = message;
            return false;
        }
    }

    error.clear();
    return true;
}

cv::Size FreeTypeTextRenderer::Measure(const std::string& text)
{
    if (!IsInitialized() || text.empty())
        return cv::Size();

    std::map<std::string, cv::Size>::const_iterator cached =
        impl_->measurements.find(text);
    if (cached != impl_->measurements.end())
        return cached->second;

    Impl::Geometry geometry;
    if (!impl_->ComputeGeometry(text, geometry))
        return cv::Size();
    impl_->measurements[text] = geometry.size;
    return geometry.size;
}

bool FreeTypeTextRenderer::Draw(cv::Mat& canvas,
                                const std::string& text,
                                const cv::Point& top_left,
                                const cv::Scalar& color)
{
    if (!IsInitialized() || text.empty() ||
        canvas.empty() || canvas.type() != CV_8UC3)
    {
        return false;
    }

    std::string key = Impl::SurfaceKey(text, color);
    std::map<std::string, Impl::Surface>::iterator cached =
        impl_->surfaces.find(key);
    if (cached == impl_->surfaces.end())
    {
        if (impl_->surfaces.size() >= kMaxCachedSurfaces)
            impl_->surfaces.clear();
        Impl::Surface surface;
        if (!impl_->BuildSurface(text, color, key, surface))
            return false;
        cached = impl_->surfaces.find(key);
        if (cached == impl_->surfaces.end())
            return false;
    }

    const cv::Mat& image = cached->second.image;
    const cv::Mat& alpha = cached->second.alpha;
    int start_x = std::max(0, top_left.x);
    int start_y = std::max(0, top_left.y);
    int end_x = std::min(canvas.cols, top_left.x + image.cols);
    int end_y = std::min(canvas.rows, top_left.y + image.rows);
    if (start_x >= end_x || start_y >= end_y)
        return false;

    for (int y = start_y; y < end_y; ++y)
    {
        const unsigned char* source =
            image.ptr(y - top_left.y);
        const unsigned char* source_alpha =
            alpha.ptr(y - top_left.y);
        unsigned char* destination = canvas.ptr(y);
        for (int x = start_x; x < end_x; ++x)
        {
            int source_x = x - top_left.x;
            int coverage = source_alpha[source_x];
            if (coverage == 0)
                continue;
            int inverse = 255 - coverage;
            unsigned char* dst = destination + x * 3;
            const unsigned char* src = source + source_x * 3;
            dst[0] = (unsigned char)(
                (src[0] * coverage + dst[0] * inverse + 127) / 255);
            dst[1] = (unsigned char)(
                (src[1] * coverage + dst[1] * inverse + 127) / 255);
            dst[2] = (unsigned char)(
                (src[2] * coverage + dst[2] * inverse + 127) / 255);
        }
    }
    return true;
}
