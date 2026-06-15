#pragma once
#include <string>
#include <vector>

// Turns an arbitrary photo into a grayscale silhouette mask suitable for
// seeding ParticleSystem: foreground subject -> bright, background -> black.
namespace ImageProcessor {

struct Silhouette {
    std::vector<unsigned char> data; // single channel, w*h
    int width = 0;
    int height = 0;
    bool valid = false;
};

// Public entry point. Tries Apple Vision Framework's neural subject
// extraction first (works on any background -- people, statues, animals,
// products, food, etc.), then falls back to the corner flood-fill below
// if Vision is unavailable or didn't find a subject.
Silhouette extractSilhouette(const std::string& path);

// Fallback: estimates the background by flood-filling from the image
// border. Works for studio-style photos on plain/gradient backdrops but
// fails on cluttered natural backgrounds.
Silhouette extractSilhouetteFloodFill(const std::string& path);

}
