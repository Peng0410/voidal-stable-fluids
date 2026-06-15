#include "ParticleSystem.h"
#include "ImageProcessor.h"
#include <vector>
#include <random>
#include <algorithm>
#include <utility>
#include <tuple>
#include <iostream>
#include <cmath>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// --- Smooth value noise, used to carve organic "decay" holes into the dust ---
// A low-frequency noise field driving particle removal produces large
// contiguous gaps (chunks crumbled away) rather than uniform salt-and-pepper
// thinning, giving the figure a "decayed but still legible" look.
namespace {
float hash2(float x, float y) {
    float h = std::sin(x * 127.1f + y * 311.7f) * 43758.5453f;
    return h - std::floor(h);
}
float valueNoise(float x, float y) {
    float xi = std::floor(x), yi = std::floor(y);
    float xf = x - xi, yf = y - yi;
    float a = hash2(xi, yi);
    float b = hash2(xi + 1.0f, yi);
    float c = hash2(xi, yi + 1.0f);
    float d = hash2(xi + 1.0f, yi + 1.0f);
    float ux = xf * xf * (3.0f - 2.0f * xf);
    float uy = yf * yf * (3.0f - 2.0f * yf);
    return a * (1.0f - ux) * (1.0f - uy) + b * ux * (1.0f - uy) +
           c * (1.0f - ux) * uy + d * ux * uy;
}
float fbm(float x, float y) {
    float v = 0.0f, amp = 0.5f;
    for (int i = 0; i < 4; i++) {
        v += amp * valueNoise(x, y);
        x *= 2.0f; y *= 2.0f; amp *= 0.5f;
    }
    return v;
}
}

void ParticleSystem::setupVAO(GLuint vaoId, GLuint vboId) {
    glBindVertexArray(vaoId);
    glBindBuffer(GL_ARRAY_BUFFER, vboId);

    const GLsizei stride = FLOATS_PER_PARTICLE * sizeof(float);
    glEnableVertexAttribArray(0); // pos
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, (void*)(0 * sizeof(float)));
    glEnableVertexAttribArray(1); // vel
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2); // home
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(4 * sizeof(float)));
    glEnableVertexAttribArray(3); // color
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(4); // type
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, stride, (void*)(9 * sizeof(float)));

    glBindVertexArray(0);
}

std::vector<float> ParticleSystem::buildParticleData(const std::string& buddhaImagePath) const {
    std::vector<float> data;
    int maxBuddhaParticles = this->maxBuddhaParticles;
    int sandParticles = this->sandParticleCount;

    // Footprint of the image region in normalized [0,1]^2 sim space. Computed
    // from the image's aspect ratio below if it loads successfully; the sand
    // dune is shaped to sit under this same footprint so it doesn't look like
    // an unrelated block wider than the figure.
    const float maxRegionW = 0.75f;
    const float maxRegionH = 0.8f;
    const float bottomMargin = 0.06f;
    float regionW = maxRegionW;
    float regionH = maxRegionH;

    // Positions (and brightness) of silhouette-outline pixels, collected
    // below while seeding the buddha dust. Used afterwards to spawn the
    // ambient erosion sand at points along the figure's edge.
    std::vector<std::tuple<float, float, float>> edgePixels;

    // --- Seed buddha dust particles from the image ---
    // The image is run through a background-subtraction silhouette extractor
    // so any photo (e.g. a statue against a plain backdrop) can be used, not
    // just pre-made grayscale masks.
    ImageProcessor::Silhouette sil = ImageProcessor::extractSilhouette(buddhaImagePath);
    if (!sil.valid) {
        std::cerr << "ParticleSystem: failed to load " << buddhaImagePath << std::endl;
    } else {
        int w = sil.width, h = sil.height;
        const unsigned char* img = sil.data.data();

        // Collect candidate bright pixels, then randomly subsample to maxBuddhaParticles.
        std::vector<std::pair<int,int>> bright;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                unsigned char v = img[y * w + x];
                if (v > 18) bright.emplace_back(x, y);
            }
        }
        std::mt19937 rng(42);
        std::shuffle(bright.begin(), bright.end(), rng);
        int n = std::min((int)bright.size(), maxBuddhaParticles);

        // Small per-particle jitter so dust doesn't sit on a perfectly
        // regular pixel grid -- a perfect grid produces a moire pattern once
        // particles settle back to their home positions (worse the longer
        // the sim sits idle, and worse at some window sizes/zoom levels).
        std::uniform_real_distribution<float> jitterDist(-0.4f, 0.4f);

        // Fit the image into the upper portion of the box, preserving its
        // aspect ratio so tall/narrow figures aren't stretched into squares.
        // Particle positions live in normalized [0,1]^2 sim space, but that
        // space is stretched onto a non-square box (x * boxWidth, y *
        // boxHeight), so the target region's aspect ratio must be
        // pre-corrected by boxHeight/boxWidth to come out square in world
        // units.
        float imgAspect = (float)w / (float)h;
        float aspect = imgAspect * (boxHeight / boxWidth);
        if (aspect >= maxRegionW / maxRegionH) {
            regionW = maxRegionW;
            regionH = maxRegionW / aspect;
        } else {
            regionH = maxRegionH;
            regionW = maxRegionH * aspect;
        }

        // A pixel is on the silhouette's outline if it's bright but has a
        // background (or out-of-bounds) neighbor. Only these "edge" particles
        // get the idle erosion/fall animation, so loose dust appears to crumble
        // off the contour of the figure rather than the whole image dissolving.
        auto isBackgroundPx = [&](int x, int y) {
            if (x < 0 || x >= w || y < 0 || y >= h) return true;
            return img[y * w + x] <= 18;
        };

        for (int i = 0; i < n; i++) {
            auto [x, y] = bright[i];
            unsigned char v = img[y * w + x];
            float brightness = v / 255.0f;

            // Normalized position; flip Y so image-top maps to sim-space top.
            float px = (x + 0.5f) / w;
            float py = 1.0f - (y + 0.5f) / h;

            float homeX = 0.5f + (px - 0.5f) * regionW + jitterDist(rng) * (regionW / w);
            float homeY = bottomMargin + py * regionH + jitterDist(rng) * (regionH / h);

            // "Decayed but legible" erosion, in two passes:
            //
            // Pass 1: the original fbm field, with the original threshold,
            // so the existing right-side decay holes keep their size and
            // location exactly as before.
            float d1 = fbm(homeX * 8.0f, homeY * 8.0f);
            float keepThreshold1 = 0.42f - brightness * 0.34f;
            if (d1 < keepThreshold1) continue;
            // Pass 2: a SECOND fbm field whose brightness bias is REVERSED
            // -- holes appear preferentially in BRIGHT regions instead of
            // dim ones. Pass 1 already eats the shadow areas, so Pass 2
            // specifically targets what's left: the highlights on the
            // face's right cheek, the temple/eye area, the shoulder
            // ridges. Different scale (6.5/7.5) and spatial offset
            // (19.3/31.7) place the d2 patches in different spots from
            // d1, so this isn't just deepening Pass-1 holes -- it adds
            // distinct, bilaterally-distributed decay.
            float d2 = fbm(homeX * 6.5f + 19.3f, homeY * 7.5f + 31.7f);
            float keepThreshold2 = 0.10f + brightness * 0.25f;
            if (d2 < keepThreshold2) continue;
            // Pass 3: head/face-region erosion. The first two passes' noise
            // scales (6.5-8.0) produce chunks roughly 1/7 of the box wide
            // -- larger than the entire face, so they tend to either
            // engulf or skip it, leaving the face un-eroded while the
            // body crumbles around it. A finer third field (scale ~18-20),
            // smoothly weighted to the upper region where the head sits,
            // breaks the face into face-scale chunks that match the body's
            // decay distribution. Brightness factor keeps the chunkiness
            // biased toward highlights (cheek/forehead) rather than
            // already-shadowed eye sockets.
            float fw = std::clamp((homeY - 0.55f) / 0.15f, 0.0f, 1.0f);
            float faceWeight = fw * fw * (3.0f - 2.0f * fw);
            float d3 = fbm(homeX * 18.0f + 53.1f, homeY * 20.0f + 41.7f);
            float keepThreshold3 = faceWeight * (0.10f + brightness * 0.25f);
            if (d3 < keepThreshold3) continue;

            bool isEdge = isBackgroundPx(x - 1, y) || isBackgroundPx(x + 1, y) ||
                          isBackgroundPx(x, y - 1) || isBackgroundPx(x, y + 1);
            if (isEdge) edgePixels.emplace_back(homeX, homeY, brightness);

            // pos, vel
            data.push_back(homeX); data.push_back(homeY);
            data.push_back(0.0f); data.push_back(0.0f);
            // home
            data.push_back(homeX); data.push_back(homeY);
            // color: cool white with slight gold tint, scaled by brightness
            data.push_back(brightness * 0.97f);
            data.push_back(brightness * 0.98f);
            data.push_back(brightness * 1.0f);
            // type: 0.0 = buddha dust (always intact, never removed)
            data.push_back(0.0f);
        }
    }

    // --- Seed sand particles forming a dune at the bottom ---
    {
        std::mt19937 rng(1234);
        std::uniform_real_distribution<float> distX(0.0f, 1.0f);
        std::uniform_real_distribution<float> jitter(-0.01f, 0.01f);

        for (int i = 0; i < sandParticles; i++) {
            // Spread the dune across the same horizontal footprint as the
            // image region (centered, width = regionW) rather than the full
            // box width, so it reads as the figure's base instead of an
            // unrelated rectangular slab.
            float x = 0.5f + (distX(rng) - 0.5f) * regionW;
            // Dune profile: tallest near center, tapering toward edges, plus noise.
            // Fill the area under the dune curve (not just its surface) so
            // the pile reads as a solid mound rather than a thin line.
            float center = std::abs(x - 0.5f) * 2.0f / regionW; // 0 at center, 1 at edges
            float duneHeight = 0.12f * (1.0f - center * center) + 0.02f;
            float homeYOffset = std::max(0.0f, duneHeight * distX(rng) + jitter(rng));

            float startY = floorY + homeYOffset;
            float startX = x + jitter(rng);

            data.push_back(startX); data.push_back(startY);
            data.push_back(0.0f); data.push_back(0.0f);
            // home.x unused for sand, home.y = per-particle floor offset
            data.push_back(0.0f); data.push_back(homeYOffset);
            // color: neutral ash-gray tone
            data.push_back(0.80f);
            data.push_back(0.81f);
            data.push_back(0.84f);
            // type
            data.push_back(1.0f);
        }
    }

    // --- Seed ambient erosion sand ---
    // A small fixed pool of grains that continuously cycle: each spawns at
    // a point on the silhouette's edge, falls into the dune, rests, then
    // resets back to its spawn point (see particle_update.vert). This gives
    // an ongoing sense of the figure crumbling/decaying over time, without
    // ever removing a particle from the image itself.
    if (!edgePixels.empty()) {
        std::mt19937 rng(777);
        std::uniform_int_distribution<size_t> pick(0, edgePixels.size() - 1);
        // Per-grain jitter on the spawn point. Crucial: the fall cycle timing
        // and rest height are hashed from aHome in the shader, so if grains
        // shared an identical aHome they'd move in perfect lockstep and stack
        // onto the same pixel -- additive blending then renders that as a
        // pulsing bright dot. Unique homes stagger them and spread the column.
        std::uniform_real_distribution<float> ajit(-0.015f, 0.015f);
        int ambientCount = std::min<int>(12000, (int)edgePixels.size() * 16);

        for (int i = 0; i < ambientCount; i++) {
            auto [ex, ey, brightness] = edgePixels[pick(rng)];
            float homeX = ex + ajit(rng);
            float homeY = ey + ajit(rng);

            data.push_back(homeX); data.push_back(homeY);
            data.push_back(0.0f); data.push_back(0.0f);
            // home: spawn point on the figure's edge
            data.push_back(homeX); data.push_back(homeY);
            // color: matches the dust it's crumbling from
            data.push_back(brightness * 0.97f);
            data.push_back(brightness * 0.98f);
            data.push_back(brightness * 1.0f);
            // type
            data.push_back(2.0f);
        }
    }

    return data;
}

void ParticleSystem::init(const std::string& buddhaImagePath, int maxBuddhaParticles, int sandParticles,
                           float boxWidth, float boxHeight) {
    this->maxBuddhaParticles = maxBuddhaParticles;
    this->sandParticleCount = sandParticles;
    this->boxWidth = boxWidth;
    this->boxHeight = boxHeight;

    updateShader = Shader("shaders/particle_update.vert", "shaders/particle_update.frag",
                           {"tfPos", "tfVel", "tfHome", "tfColor", "tfType"});
    renderShader = Shader("shaders/particle_render.vert", "shaders/particle_render.frag");

    reload(buddhaImagePath);
}

void ParticleSystem::reload(const std::string& buddhaImagePath) {
    std::vector<float> data = buildParticleData(buddhaImagePath);
    count = (int)(data.size() / FLOATS_PER_PARTICLE);

    if (vbo[0] != 0) {
        glDeleteBuffers(2, vbo);
        glDeleteVertexArrays(2, vao);
    }

    glGenBuffers(2, vbo);
    glGenVertexArrays(2, vao);

    glBindBuffer(GL_ARRAY_BUFFER, vbo[0]);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_DYNAMIC_DRAW);

    glBindBuffer(GL_ARRAY_BUFFER, vbo[1]);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), nullptr, GL_DYNAMIC_DRAW);

    setupVAO(vao[0], vbo[0]);
    setupVAO(vao[1], vbo[1]);

    current = 0;

    std::cout << "ParticleSystem: " << count << " particles ("
              << (count - sandParticleCount) << " buddha dust, " << sandParticleCount << " sand)" << std::endl;
}

void ParticleSystem::destroy() {
    glDeleteBuffers(2, vbo);
    glDeleteVertexArrays(2, vao);
}

void ParticleSystem::update(float dt, float time, GLuint velocityFieldTex) {
    updateShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, velocityFieldTex);
    updateShader.setInt("uVelocityField", 0);
    updateShader.setFloat("uDt", dt);
    updateShader.setFloat("uSpringK", springK);
    updateShader.setFloat("uFluidInfluence", fluidInfluence);
    updateShader.setFloat("uDamping", damping);
    updateShader.setFloat("uGravity", gravity);
    updateShader.setFloat("uFloorY", floorY);
    updateShader.setFloat("uTime", time);

    int next = 1 - current;

    glEnable(GL_RASTERIZER_DISCARD);
    glBindVertexArray(vao[current]);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, vbo[next]);
    glBeginTransformFeedback(GL_POINTS);
    glDrawArrays(GL_POINTS, 0, count);
    glEndTransformFeedback();
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);
    glBindVertexArray(0);
    glDisable(GL_RASTERIZER_DISCARD);

    current = next;
}

int ParticleSystem::countSandForDebug() const {
    std::vector<float> data(count * FLOATS_PER_PARTICLE);
    glBindBuffer(GL_ARRAY_BUFFER, vbo[current]);
    glGetBufferSubData(GL_ARRAY_BUFFER, 0, data.size() * sizeof(float), data.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    int n = 0;
    for (int i = 0; i < count; i++) {
        if (data[i * FLOATS_PER_PARTICLE + 9] >= 0.5f) n++;
    }
    return n;
}

void ParticleSystem::render(const glm::mat4& viewProj, float boxWidth, float boxHeight) {
    renderShader.use();
    renderShader.setMat4("uViewProj", viewProj);
    renderShader.setFloat("uPointSize", pointSize);
    renderShader.setFloat("uBoxWidth", boxWidth);
    renderShader.setFloat("uBoxHeight", boxHeight);

    glBindVertexArray(vao[current]);
    glDrawArrays(GL_POINTS, 0, count);
    glBindVertexArray(0);
}
