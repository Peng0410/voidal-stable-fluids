#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <iostream>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "FluidSolver.h"
#include "ParticleSystem.h"
#include "Renderer.h"
#include "FileDialog.h"
#include "HUD.h"

static FluidSolver* g_fluid = nullptr;
static Renderer* g_renderer = nullptr;
static bool g_loadImageRequested = false;
static bool g_cursorToggleRequested = false;
// When the user drops a file onto the window, the OS hands the path to GLFW
// which calls our drop callback. We stash the path here for the main loop
// to consume, so the GLFW callback stays free of slow work (image decode +
// silhouette flood-fill + particle re-seed).
static std::string g_droppedImagePath;

static double g_mouseX = 0, g_mouseY = 0;
static double g_prevMouseX = 0, g_prevMouseY = 0;
static bool g_firstMouse = true;
static bool g_cursorHidden = false;
// Splat is hover-driven: any cursor motion inside the window stirs the fluid.
// We still need to know when the cursor enters/leaves so the "previous"
// position can be reset on re-entry; otherwise a long stay outside followed
// by re-entry would produce one huge synthetic delta.
static bool g_cursorInWindow = true;

static void framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    if (width == 0 || height == 0) return;
    glViewport(0, 0, width, height);
    if (g_renderer) g_renderer->resize(width, height);
}

static void cursorPosCallback(GLFWwindow* window, double x, double y) {
    g_mouseX = x;
    g_mouseY = y;
}

static void cursorEnterCallback(GLFWwindow* window, int entered) {
    g_cursorInWindow = (entered == GLFW_TRUE);
    // Restart the delta accumulator so the first move after re-entering
    // doesn't splat a giant velocity built from the off-window jump.
    g_firstMouse = true;
}

static void dropCallback(GLFWwindow* window, int count, const char** paths) {
    // GLFW gives us native OS file paths when the user drags files onto the
    // window. We just take the first; this app is for one image at a time.
    if (count > 0 && paths && paths[0]) {
        g_droppedImagePath = paths[0];
    }
}

static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (key == GLFW_KEY_O && action == GLFW_PRESS) {
        g_loadImageRequested = true;
    }
    if (key == GLFW_KEY_H && action == GLFW_PRESS) {
        // Defer the actual GLFW input-mode change to the main loop so the
        // callback stays free of GLFW state mutations.
        g_cursorToggleRequested = true;
    }
}

int main() {
    if (!glfwInit()) {
        std::cerr << "Failed to init GLFW" << std::endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);

    int winW = 1000, winH = 1400;
    GLFWwindow* window = glfwCreateWindow(winW, winH, "Image Dust - Stable Fluids", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, cursorPosCallback);
    glfwSetCursorEnterCallback(window, cursorEnterCallback);
    glfwSetKeyCallback(window, keyCallback);
    glfwSetDropCallback(window, dropCallback);

    int fbW, fbH;
    glfwGetFramebufferSize(window, &fbW, &fbH);

    FluidSolver fluid;
    fluid.init(256, 256);
    g_fluid = &fluid;

    Renderer renderer;
    renderer.init(fbW, fbH);
    g_renderer = &renderer;

    const char* initialImageEnv = std::getenv("BUDDHA_IMAGE");
    std::string initialImage = initialImageEnv ? initialImageEnv : "assets/images.jpeg";

    ParticleSystem particles;
    particles.init(initialImage, 150000, 25000, renderer.boxWidth, renderer.boxHeight);
    std::cout << "Press O to load an image and turn it into glowing dust." << std::endl;

    HUD hud;
    hud.init();
    std::string statusMessage;
    double statusMessageUntil = 0.0;

    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);

    double lastTime = glfwGetTime();

    // Debug aid: if BUDDHA_DEBUG_FRAMES is set, run that many frames, dump a
    // screenshot of the final frame to /tmp/buddha_debug.png, and exit.
    const char* debugFramesEnv = std::getenv("BUDDHA_DEBUG_FRAMES");
    int debugFrames = debugFramesEnv ? std::atoi(debugFramesEnv) : 0;
    int frameCount = 0;

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        dt = glm::clamp(dt, 0.0f, 1.0f / 30.0f);
        lastTime = now;

        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(window, true);
        }

        // Two ways to load a new image: O key -> native dialog, OR drag-and-drop.
        // Both funnel into the same reload path here.
        std::string pendingLoad;
        if (g_loadImageRequested) {
            g_loadImageRequested = false;
            pendingLoad = FileDialog::openImageDialog();
        } else if (!g_droppedImagePath.empty()) {
            pendingLoad = g_droppedImagePath;
            g_droppedImagePath.clear();
        }
        if (!pendingLoad.empty()) {
            std::cout << "Loading image: " << pendingLoad << std::endl;
            particles.reload(pendingLoad);
            // Show only the filename in the status (full paths get long).
            std::string display = pendingLoad;
            size_t slash = display.find_last_of("/\\");
            if (slash != std::string::npos) display = display.substr(slash + 1);
            statusMessage = "Loaded: " + display;
            statusMessageUntil = now + 3.0;
        }

        if (g_cursorToggleRequested) {
            g_cursorToggleRequested = false;
            g_cursorHidden = !g_cursorHidden;
            // HIDDEN (not DISABLED) so the cursor is invisible inside the
            // window but glfwGetCursorPos still returns the real screen
            // coordinates -- the fluid splat input stays accurate.
            glfwSetInputMode(window, GLFW_CURSOR,
                             g_cursorHidden ? GLFW_CURSOR_HIDDEN : GLFW_CURSOR_NORMAL);
            statusMessage = g_cursorHidden ? "Cursor hidden" : "Cursor visible";
            statusMessageUntil = now + 2.0;
        }

        // In debug mode, simulate a hover drag through the buddha to test
        // interaction. Map "drag-active" to "cursor inside the window with
        // updating position" under the new hover-driven splat model.
        bool doDebugDrag = std::getenv("BUDDHA_DEBUG_DRAG") != nullptr;
        if (doDebugDrag && debugFrames > 0 && frameCount > debugFrames / 2 && frameCount < debugFrames * 3 / 4) {
            if (!g_cursorInWindow) g_firstMouse = true;
            g_cursorInWindow = true;
            g_mouseX = winW * 0.5 + (frameCount - debugFrames / 2) * 4.0;
            g_mouseY = winH * 0.5;
        } else if (doDebugDrag && debugFrames > 0) {
            g_cursorInWindow = false;
            g_firstMouse = true;
        }

        // --- Hover-driven splat: any cursor motion inside the window stirs
        //     the fluid. No button required.
        if (g_cursorInWindow) {
            // Cursor callbacks report positions in window (screen) coordinates,
            // which differ from framebuffer pixels on Retina/HiDPI displays —
            // normalize against the window size to keep splats aligned with
            // the cursor.
            int w, h;
            glfwGetWindowSize(window, &w, &h);
            glm::vec2 posNorm((float)(g_mouseX / w), 1.0f - (float)(g_mouseY / h));

            if (!g_firstMouse) {
                glm::vec2 prevNorm((float)(g_prevMouseX / w), 1.0f - (float)(g_prevMouseY / h));
                glm::vec2 delta = posNorm - prevNorm;
                // Threshold guards against constant dye injection when the
                // cursor is stationary; small sub-pixel jitter wouldn't move
                // anything visibly but would keep dumping dye into the field.
                if (glm::length(delta) > 1e-5f) {
                    glm::vec2 velocity = delta * 250.0f; // fluid-grid units/sec
                    glm::vec3 color(0.9f, 0.95f, 1.0f);  // cool white "holy" dye
                    fluid.splat(posNorm, velocity, color, 0.0008f);
                }
            }
            g_firstMouse = false;
            g_prevMouseX = g_mouseX;
            g_prevMouseY = g_mouseY;
        }

        // --- Simulation ---
        fluid.step(dt);
        particles.update(dt, (float)now, fluid.velocityTexture());

        // --- Render ---
        glm::mat4 viewProj = renderer.computeViewProj();

        renderer.beginScene();
        renderer.drawRoom(viewProj, (float)now);

        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE); // additive
        glDepthMask(GL_FALSE);
        particles.render(viewProj, renderer.boxWidth, renderer.boxHeight);
        glDepthMask(GL_TRUE);

        if (debugFrames > 0 && frameCount == debugFrames - 1) {
            // Inspect raw HDR scene texture values before tonemap.
            int sw = renderer.sceneWidthForDebug();
            int sh = renderer.sceneHeightForDebug();
            std::vector<float> sceneData(sw * sh * 4);
            glBindTexture(GL_TEXTURE_2D, renderer.sceneTextureForDebug());
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, sceneData.data());
            float mn = 1e9f, mx = -1e9f;
            double sum = 0;
            for (size_t i = 0; i < sceneData.size(); i += 4) {
                float v = sceneData[i];
                mn = std::min(mn, v);
                mx = std::max(mx, v);
                sum += v;
            }
            std::cout << "Scene R channel: min=" << mn << " max=" << mx
                      << " mean=" << (sum / (sw * sh)) << std::endl;
        }

        if (std::getenv("BUDDHA_DEBUG_RAW")) {
            renderer.compositeRaw();
        } else {
            renderer.composite((float)now);
        }

        // --- HUD overlay ---
        {
            int w, h;
            glfwGetFramebufferSize(window, &w, &h);
            hud.render("Hover: stir   |   Drop image OR press O: load   |   H: hide cursor   |   Esc: quit",
                       12, 12, 2.0f, glm::vec3(0.85f, 0.9f, 1.0f), w, h);
            if (!statusMessage.empty() && now < statusMessageUntil) {
                hud.render(statusMessage, 12, 40, 2.0f, glm::vec3(1.0f, 0.9f, 0.6f), w, h);
            }
        }

        if (debugFrames > 0 && frameCount == debugFrames - 1) {
            int w, h;
            glfwGetFramebufferSize(window, &w, &h);
            std::vector<unsigned char> pixels(w * h * 3);
            glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
            // Flip vertically (OpenGL reads bottom-up).
            std::vector<unsigned char> flipped(w * h * 3);
            for (int y = 0; y < h; y++) {
                memcpy(&flipped[y * w * 3], &pixels[(h - 1 - y) * w * 3], w * 3);
            }
            stbi_write_png("/tmp/buddha_debug.png", w, h, 3, flipped.data(), w * 3);
            std::cout << "Wrote /tmp/buddha_debug.png at frame " << frameCount << std::endl;
        }

        glfwSwapBuffers(window);

        if (debugFrames > 0 && ++frameCount >= debugFrames) {
            glfwSetWindowShouldClose(window, true);
        }
    }

    particles.destroy();
    fluid.destroy();
    renderer.destroy();
    hud.destroy();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
