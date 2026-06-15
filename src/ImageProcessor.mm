#include "ImageProcessor.h"
#include "stb_image.h"
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>
#import <CoreVideo/CoreVideo.h>
#include <algorithm>
#include <cmath>
#include <iostream>

namespace ImageProcessor {

// Tries Apple's Vision Framework subject-extraction model. Same neural net
// that powers iOS's "lift subject from background" feature. Works on
// arbitrary backgrounds (cluttered scenes, indoor/outdoor photos, etc.) --
// not just plain backdrops -- so the particle system can accept any input
// image the user drags in.
//
// Requires macOS 14.0+ for VNGenerateForegroundInstanceMaskRequest. Returns
// an invalid Silhouette on older systems or if no subject is detected, so
// the caller can fall back to the flood-fill path.
static Silhouette extractSilhouetteVision(const std::string& path) {
    Silhouette result;

    if (@available(macOS 14.0, *)) {
        // continue
    } else {
        return result;
    }

    @autoreleasepool {
        NSString* nsPath = [NSString stringWithUTF8String:path.c_str()];
        if (!nsPath) return result;
        NSURL* url = [NSURL fileURLWithPath:nsPath];
        if (!url) return result;

        VNImageRequestHandler* handler =
            [[VNImageRequestHandler alloc] initWithURL:url options:@{}];
        VNGenerateForegroundInstanceMaskRequest* request =
            [[VNGenerateForegroundInstanceMaskRequest alloc] init];

        NSError* error = nil;
        BOOL ok = [handler performRequests:@[request] error:&error];
        if (!ok || request.results.count == 0) {
            if (error) {
                std::cerr << "Vision: request failed: "
                          << [[error localizedDescription] UTF8String] << std::endl;
            }
            [request release];
            [handler release];
            return result;
        }

        VNInstanceMaskObservation* obs =
            (VNInstanceMaskObservation*)request.results.firstObject;
        if (!obs || obs.allInstances.count == 0) {
            [request release];
            [handler release];
            return result;
        }

        NSError* maskError = nil;
        CVPixelBufferRef maskBuffer =
            [obs generateScaledMaskForImageForInstances:obs.allInstances
                                     fromRequestHandler:handler
                                                  error:&maskError];
        [request release];
        [handler release];

        if (!maskBuffer) {
            if (maskError) {
                std::cerr << "Vision: mask generation failed: "
                          << [[maskError localizedDescription] UTF8String] << std::endl;
            }
            return result;
        }

        size_t mw = CVPixelBufferGetWidth(maskBuffer);
        size_t mh = CVPixelBufferGetHeight(maskBuffer);
        OSType fmt = CVPixelBufferGetPixelFormatType(maskBuffer);
        size_t bpr = CVPixelBufferGetBytesPerRow(maskBuffer);

        CVPixelBufferLockBaseAddress(maskBuffer, kCVPixelBufferLock_ReadOnly);
        const void* base = CVPixelBufferGetBaseAddress(maskBuffer);

        // Threshold the soft mask to a hard foreground bitmap. The particle
        // system seeds one particle per bright silhouette pixel, so a binary
        // mask is more appropriate than a soft alpha.
        std::vector<unsigned char> maskBin(mw * mh, 0);
        if (fmt == kCVPixelFormatType_OneComponent32Float) {
            for (size_t y = 0; y < mh; y++) {
                const float* row = (const float*)((const char*)base + y * bpr);
                for (size_t x = 0; x < mw; x++) {
                    maskBin[y * mw + x] = (row[x] >= 0.5f) ? 255 : 0;
                }
            }
        } else if (fmt == kCVPixelFormatType_OneComponent8) {
            for (size_t y = 0; y < mh; y++) {
                const uint8_t* row = (const uint8_t*)((const char*)base + y * bpr);
                for (size_t x = 0; x < mw; x++) {
                    maskBin[y * mw + x] = (row[x] >= 128) ? 255 : 0;
                }
            }
        } else {
            std::cerr << "Vision: unexpected mask pixel format 0x"
                      << std::hex << fmt << std::dec << std::endl;
            CVPixelBufferUnlockBaseAddress(maskBuffer, kCVPixelBufferLock_ReadOnly);
            CVPixelBufferRelease(maskBuffer);
            return result;
        }

        CVPixelBufferUnlockBaseAddress(maskBuffer, kCVPixelBufferLock_ReadOnly);
        CVPixelBufferRelease(maskBuffer);

        // Re-load the original photo via stb_image so we can sample
        // grayscale brightness for the foreground pixels -- this gives the
        // particle dust its internal shading (highlights vs shadows on the
        // subject) instead of a flat silhouette stamp.
        int iw, ih, channels;
        unsigned char* img = stbi_load(path.c_str(), &iw, &ih, &channels, 3);
        if (!img) {
            std::cerr << "Vision: stbi_load failed for brightness sampling" << std::endl;
            return result;
        }

        // Vision's scaled mask is at the image's natural pixel dimensions,
        // but be defensive and resample by proportion in case it isn't.
        auto sampleGray = [&](size_t mx, size_t my) -> unsigned char {
            int ix = std::min((int)(((float)(mx) + 0.5f) / (float)mw * iw), iw - 1);
            int iy = std::min((int)(((float)(my) + 0.5f) / (float)mh * ih), ih - 1);
            const unsigned char* p = img + (iy * iw + ix) * 3;
            return (unsigned char)(0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]);
        };

        // Contrast-stretch within the foreground region.
        unsigned char minV = 255, maxV = 0;
        for (size_t i = 0; i < mw * mh; i++) {
            if (maskBin[i] == 0) continue;
            unsigned char gray = sampleGray(i % mw, i / mw);
            minV = std::min(minV, gray);
            maxV = std::max(maxV, gray);
        }
        if (maxV <= minV) maxV = (unsigned char)std::min(255, minV + 1);

        result.data.resize(mw * mh);
        for (size_t i = 0; i < mw * mh; i++) {
            if (maskBin[i] == 0) {
                result.data[i] = 0;
                continue;
            }
            unsigned char gray = sampleGray(i % mw, i / mw);
            float t = (float)(gray - minV) / (float)(maxV - minV);
            t = std::clamp(t, 0.0f, 1.0f);
            // Keep even the darkest subject pixels visible.
            t = 0.25f + 0.75f * t;
            result.data[i] = (unsigned char)std::round(t * 255.0f);
        }

        stbi_image_free(img);
        result.width = (int)mw;
        result.height = (int)mh;
        result.valid = true;

        std::cout << "ImageProcessor: Vision extracted subject ("
                  << mw << "x" << mh << ", " << obs.allInstances.count
                  << " instance(s))" << std::endl;
        return result;
    }
}

Silhouette extractSilhouette(const std::string& path) {
    Silhouette r = extractSilhouetteVision(path);
    if (r.valid) return r;
    std::cout << "ImageProcessor: Vision unavailable/no subject -- "
                 "falling back to flood-fill" << std::endl;
    return extractSilhouetteFloodFill(path);
}

}
