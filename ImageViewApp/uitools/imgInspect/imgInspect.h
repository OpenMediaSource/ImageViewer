// https://github.com/CedricGuillemet/imgInspect
//
// The MIT License(MIT)
//
// Copyright(c) 2019 Cedric Guillemet
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files(the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and / or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions :
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//
/*
example
Image pickerImage;
ImGui::ImageButton(pickerImage.textureID, ImVec2(pickerImage.mWidth, pickerImage.mHeight));
ImRect rc = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
// pixelCoord is in texture pixels, with a top-left origin. When the image is
// displayed zoomed/panned, map the mouse through the same transform first.
ImVec2 pixelCoord = (io.MousePos - rc.Min) / rc.GetSize() * ImVec2(pickerImage.mWidth, pickerImage.mHeight);
                        





if (io.KeyShift && io.MouseDown[0] &&
    pixelCoord.x >= 0.f && pixelCoord.y >= 0.f &&
    pixelCoord.x < pickerImage.mWidth && pixelCoord.y < pickerImage.mHeight)
{
    ImageInspect::inspect(pickerImage.mWidth, pickerImage.mHeight, 4,
        pickerImage.GetBits(), pixelCoord);
}
*/
#pragma once

namespace ImageInspect
{
    // One decoded pixel with the channels present in the source data. Grayscale
    // is replicated to r/g/b so the zoom preview renders gray; a is 255 when the
    // source has no alpha channel.
    struct Pixel
    {
        unsigned char r = 0;
        unsigned char g = 0;
        unsigned char b = 0;
        unsigned char a = 255;
    };

    // Reads one pixel from a tightly packed, top-to-bottom buffer. `channels`
    // must be 1 (gray), 3 (RGB) or 4 (RGBA). Returns false when the coordinate
    // is outside the image or the layout is unsupported, so callers never index
    // out of bounds.
    inline bool samplePixel(const int width, const int height, const int channels,
        const unsigned char* const bits, const int x, const int y, Pixel& out)
    {
        if (!bits || (channels != 1 && channels != 3 && channels != 4))
            return false;
        if (x < 0 || y < 0 || x >= width || y >= height)
            return false;

        const unsigned char* p =
            bits + ((size_t)y * (size_t)width + (size_t)x) * (size_t)channels;
        if (channels == 1)
        {
            out.r = out.g = out.b = p[0];
            out.a = 255;
        }
        else if (channels == 3)
        {
            out.r = p[0];
            out.g = p[1];
            out.b = p[2];
            out.a = 255;
        }
        else
        {
            out.r = p[0];
            out.g = p[1];
            out.b = p[2];
            out.a = p[3];
        }
        return true;
    }

    inline ImU32 pixelToTexel(const Pixel& p)
    {
        return IM_COL32(p.r, p.g, p.b, p.a);
    }

    inline void histogram(const int width, const int height,const int channels, const unsigned char* const bits)
    {
        if (width <= 0 || height <= 0 || !bits)
            return;
        if (channels != 1 && channels != 3 && channels != 4)
            return;

        unsigned int count[4][256] = {0};

        const unsigned char* ptrCols = bits;

        ImGui::InvisibleButton("histogram", ImVec2(512, 256));
        const size_t pixelCount = (size_t)width * (size_t)height;
        for (size_t l = 0; l < pixelCount; l++)
        {

            if (channels == 4)
            {
                count[0][*ptrCols++]++;
                count[1][*ptrCols++]++;
                count[2][*ptrCols++]++;
                count[3][*ptrCols++]++;
            }
            else if (channels == 3)
            {
                count[0][*ptrCols++]++;
                count[1][*ptrCols++]++;
                count[2][*ptrCols++]++;
            }
            else if (channels == 1)
            {
                count[0][*ptrCols++]++;
            }
        }

        unsigned int maxv = count[0][0];
        unsigned int* pCount = &count[0][0];
        for (int i = 0; i < 3 * 256; i++, pCount++)
        {
            maxv = (maxv > *pCount) ? maxv : *pCount;
        }
        if (maxv == 0)
            return;

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        const ImVec2 rmin = ImGui::GetItemRectMin();
        const ImVec2 rmax = ImGui::GetItemRectMax();
        const ImVec2 size = ImGui::GetItemRectSize();
        const float hFactor = size.y / float(maxv);

        for (int i = 0; i <= 10; i++)
        {
            float ax = rmin.x + (size.x / 10.f) * float(i);
            float ay = rmin.y + (size.y / 10.f) * float(i);
            drawList->AddLine(ImVec2(rmin.x, ay), ImVec2(rmax.x, ay), 0x80808080);
            drawList->AddLine(ImVec2(ax, rmin.y), ImVec2(ax, rmax.y), 0x80808080);
        }

        const float barWidth = (size.x / 256.f);
        for (int j = 0; j < 256; j++)
        {
            // pixel count << 2 + color index(on 2 bits)
            uint32_t cols[3] = {(count[0][j] << 2), (count[1][j] << 2) + 1, (count[2][j] << 2) + 2};
            if (cols[0] > cols[1])
                ImSwap(cols[0], cols[1]);
            if (cols[1] > cols[2])
                ImSwap(cols[1], cols[2]);
            if (cols[0] > cols[1])
                ImSwap(cols[0], cols[1]);
            float heights[3];
            uint32_t colors[3];
            uint32_t currentColor = 0xFFFFFFFF;
            for (int i = 0; i < 3; i++)
            {
                heights[i] = rmax.y - (cols[i] >> 2) * hFactor;
                colors[i] = currentColor;
                currentColor -= 0xFF << ((cols[i] & 3) * 8);
            }

            float currentHeight = rmax.y;
            const float left = rmin.x + barWidth * float(j);
            const float right = left + barWidth;
            for (int i = 0; i < 3; i++)
            {
                if (heights[i] >= currentHeight)
                {
                    continue;
                }
                drawList->AddRectFilled(ImVec2(left, currentHeight), ImVec2(right, heights[i]), colors[i]);
                currentHeight = heights[i];
            }
        }
    }
    inline void drawNormal(ImDrawList* draw_list, const ImRect& rc, float x, float y)
    {
        draw_list->AddCircle(rc.GetCenter(), rc.GetWidth() / 2.f, 0x20AAAAAA, 24, 1.f);
        draw_list->AddCircle(rc.GetCenter(), rc.GetWidth() / 4.f, 0x20AAAAAA, 24, 1.f);
        draw_list->AddLine(rc.GetCenter(), rc.GetCenter() + ImVec2(x, y) * rc.GetWidth() / 2.f, 0xFF0000FF, 2.f);
    }

    // Shows the pixel inspector tooltip for the pixel at `pixelCoord`
    // (top-left origin, pixel units). Callers must pass coordinates that are
    // already zoom/pan adjusted.
    inline void inspect(const int width,
                        const int height,
                        const int channels,
                        const unsigned char* const bits,
                        ImVec2 pixelCoord)
    {
        if (width <= 0 || height <= 0 || !bits)
            return;
        if (channels != 1 && channels != 3 && channels != 4)
            return;
        // Reject NaN/inf (mouse is not over the image) before converting to int.
        if (!(pixelCoord.x == pixelCoord.x) || !(pixelCoord.y == pixelCoord.y))
            return;

        // Clamp in float space first so an out-of-range coordinate cannot
        // overflow the int conversion, then clamp per axis to a valid pixel.
        const int basex = ImClamp(int(ImClamp(pixelCoord.x, 0.f, float(width - 1))), 0, width - 1);
        const int basey = ImClamp(int(ImClamp(pixelCoord.y, 0.f, float(height - 1))), 0, height - 1);

        ImGui::BeginTooltip();
        ImGui::BeginGroup();
        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        static const float zoomRectangleWidth = 160.f;

        // bitmap zoom
        ImGui::InvisibleButton("AnotherInvisibleMan", ImVec2(zoomRectangleWidth, zoomRectangleWidth));
        const ImRect pickRc(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        draw_list->AddRectFilled(pickRc.Min, pickRc.Max, IM_COL32(0, 0, 0, 255));
        static int zoomSize = 4;
        const float quadWidth = zoomRectangleWidth / float(zoomSize * 2 + 1);
        const ImVec2 quadSize(quadWidth, quadWidth);
        // Top-left origin: the grid's top row (y == -zoomSize) is above the
        // cursor, matching the on-screen image orientation.
        for (int y = -zoomSize; y <= zoomSize; y++)
        {
            for (int x = -zoomSize; x <= zoomSize; x++)
            {
                Pixel px;
                const ImU32 texel = samplePixel(width, height, channels, bits,
                    basex + x, basey + y, px)
                    ? pixelToTexel(px)
                    : IM_COL32(0, 0, 0, 255);
                ImVec2 pos = pickRc.Min + ImVec2(float(x + zoomSize), float(y + zoomSize)) * quadSize;
                draw_list->AddRectFilled(pos, pos + quadSize, texel);
            }
        }
        ImGui::SameLine();

        // center quad
        const ImVec2 pos = pickRc.Min + ImVec2(float(zoomSize), float(zoomSize)) * quadSize;
        draw_list->AddRect(pos, pos + quadSize, 0xFF0000FF, 0.f, 15, 2.f);

        // normal direction
        ImGui::InvisibleButton("AndOneMore", ImVec2(zoomRectangleWidth, zoomRectangleWidth));
        ImRect normRc(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
        for (int y = -zoomSize; y <= zoomSize; y++)
        {
            for (int x = -zoomSize; x <= zoomSize; x++)
            {
                Pixel px;
                const ImU32 texel = samplePixel(width, height, channels, bits,
                    basex + x, basey + y, px)
                    ? pixelToTexel(px)
                    : IM_COL32(0, 0, 0, 255);
                const ImVec2 posQuad = normRc.Min + ImVec2(float(x + zoomSize), float(y + zoomSize)) * quadSize;
                const float nx = float(texel & 0xFF) / 128.f - 1.f;
                const float ny = float((texel & 0xFF00) >> 8) / 128.f - 1.f;
                const ImRect rc(posQuad, posQuad + quadSize);
                drawNormal(draw_list, rc, nx, ny);
            }
        }
        ImGui::EndGroup();
        ImGui::SameLine();
        ImGui::BeginGroup();

        // Same pixel as the outlined center quad.
        Pixel center;
        if (!samplePixel(width, height, channels, bits, basex, basey, center))
        {
            center.r = center.g = center.b = 0;
            center.a = 255;
        }

        ImGui::Text("Coord %d %d", basex, basey);
        ImGui::Text("U %1.3f V %1.3f",
            (basex + 0.5f) / float(width), (basey + 0.5f) / float(height));
        ImGui::Separator();
        if (channels == 1)
        {
            ImGui::Text("Y 0x%02x", int(center.r));
            ImGui::Text("Y %1.3f", float(center.r) / 255.f);
        }
        else
        {
            ImGui::Text("R 0x%02x  G 0x%02x  B 0x%02x", int(center.r), int(center.g), int(center.b));
            ImGui::Text("R %1.3f G %1.3f B %1.3f",
                float(center.r) / 255.f, float(center.g) / 255.f, float(center.b) / 255.f);
            ImVec4 colHSV;
            ImGui::ColorConvertRGBtoHSV(
                float(center.r) / 255.f, float(center.g) / 255.f, float(center.b) / 255.f,
                colHSV.x, colHSV.y, colHSV.z);
            ImGui::Separator();
            ImGui::Text("H 0x%02x  S 0x%02x  V 0x%02x",
                int(colHSV.x * 255.f), int(colHSV.y * 255.f), int(colHSV.z * 255.f));
            ImGui::Text("H %1.3f S %1.3f V %1.3f", colHSV.x, colHSV.y, colHSV.z);
        }
        ImGui::Separator();
        if (channels == 4)
        {
            ImGui::Text("Alpha 0x%02x", int(center.a));
            ImGui::Text("Alpha %1.3f", float(center.a) / 255.f);
        }
        else
        {
            ImGui::Text("Alpha N/A");
        }
        ImGui::Separator();
        ImGui::Text("Size %d, %d", width, height);
        ImGui::EndGroup();
        histogram(width, height, channels, bits);
        ImGui::EndTooltip();
    }
} // namespace ImageInspect
