#include "ImageProcessor.h"
#include "stb_image.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <deque>

namespace ImageProcessor {

Silhouette extractSilhouetteFloodFill(const std::string& path) {
    Silhouette result;

    int w, h, channels;
    unsigned char* img = stbi_load(path.c_str(), &w, &h, &channels, 3); // force RGB
    if (!img) {
        std::cerr << "ImageProcessor: failed to load " << path << std::endl;
        return result;
    }

    // Studio photos often sit on a smooth gradient/vignette backdrop, so a
    // single flat background color (or even a bilinear corner fit) isn't
    // reliable. Instead, flood-fill the background starting from the image
    // border: neighboring pixels belong to the same region if their colors
    // are close, so a smooth gradient stays connected while a sharp edge
    // (background -> subject) stops the fill.
    const float tolerance = 14.0f; // max per-step color distance to flood through
    std::vector<bool> isBackground(w * h, false);
    std::vector<bool> visited(w * h, false);
    std::deque<std::pair<int,int>> queue;

    auto pixelAt = [&](int x, int y) -> unsigned char* { return img + (y * w + x) * 3; };
    auto colorDist = [&](unsigned char* a, unsigned char* b) -> float {
        float dr = (float)a[0] - b[0];
        float dg = (float)a[1] - b[1];
        float db = (float)a[2] - b[2];
        return std::sqrt(dr * dr + dg * dg + db * db);
    };

    for (int x = 0; x < w; x++) {
        queue.emplace_back(x, 0);
        queue.emplace_back(x, h - 1);
    }
    for (int y = 0; y < h; y++) {
        queue.emplace_back(0, y);
        queue.emplace_back(w - 1, y);
    }
    for (auto& [x, y] : queue) {
        visited[y * w + x] = true;
        isBackground[y * w + x] = true;
    }

    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};
    while (!queue.empty()) {
        auto [x, y] = queue.front();
        queue.pop_front();
        unsigned char* p = pixelAt(x, y);
        for (int dir = 0; dir < 4; dir++) {
            int nx = x + dx[dir];
            int ny = y + dy[dir];
            if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
            int ni = ny * w + nx;
            if (visited[ni]) continue;
            if (colorDist(p, pixelAt(nx, ny)) <= tolerance) {
                visited[ni] = true;
                isBackground[ni] = true;
                queue.emplace_back(nx, ny);
            }
        }
    }

    // Foreground brightness = grayscale value, contrast-stretched across
    // the range actually present in the subject.
    unsigned char minV = 255, maxV = 0;
    for (int i = 0; i < w * h; i++) {
        if (isBackground[i]) continue;
        unsigned char* p = img + i * 3;
        unsigned char gray = (unsigned char)(0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]);
        minV = std::min(minV, gray);
        maxV = std::max(maxV, gray);
    }
    if (maxV <= minV) maxV = (unsigned char)std::min(255, minV + 1);

    result.data.resize(w * h);
    for (int i = 0; i < w * h; i++) {
        if (isBackground[i]) {
            result.data[i] = 0;
            continue;
        }
        unsigned char* p = img + i * 3;
        unsigned char gray = (unsigned char)(0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]);
        float t = (float)(gray - minV) / (float)(maxV - minV);
        t = std::clamp(t, 0.0f, 1.0f);
        // Keep even the darkest subject pixels reasonably visible.
        t = 0.25f + 0.75f * t;
        result.data[i] = (unsigned char)std::round(t * 255.0f);
    }

    result.width = w;
    result.height = h;
    result.valid = true;

    stbi_image_free(img);
    return result;
}

}
