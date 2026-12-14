// Verbatim functions from Compositor AdjustPixels.c fa41b9b, Wonder Assembly LLC, MIT.
#include "CameraRawDetailPixels.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static double camera_clamp(double value) {
    if (value < 0) return 0;
    if (value > 1) return 1;
    return value;
}

static double rec709(double r, double g, double b) {
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

static void scale_luminance(double *r, double *g, double *b, double target) {
    target = camera_clamp(target);
    double y = rec709(*r, *g, *b);
    if (fabs(target - y) < 1e-8) return;
    if (y < 1e-8) {
        if (target > y) *r = *g = *b = target;
        return;
    }
    double scale = target / y;
    *r = camera_clamp(*r * scale);
    *g = camera_clamp(*g * scale);
    *b = camera_clamp(*b * scale);
}

static void write_premultiplied(uint8_t *p, double r, double g, double b, double alpha) {
    p[0] = (uint8_t)fmin(alpha, fmax(0.0, round(r * alpha)));
    p[1] = (uint8_t)fmin(alpha, fmax(0.0, round(g * alpha)));
    p[2] = (uint8_t)fmin(alpha, fmax(0.0, round(b * alpha)));
}

static size_t clamped_index(int index, size_t limit) {
    if (index < 0) return 0;
    if ((size_t)index >= limit) return limit - 1;
    return (size_t)index;
}

static int box_blur_plane(const float *src, float *dst, size_t width, size_t height, int radius) {
    if (radius < 1) {
        memcpy(dst, src, width * height * sizeof(float));
        return 1;
    }
    float *temp = malloc(width * height * sizeof(float));
    if (!temp) return 0;
    int window = radius * 2 + 1;
    for (size_t y = 0; y < height; ++y) {
        double sum = 0;
        for (int k = -radius; k <= radius; ++k) sum += src[y * width + clamped_index(k, width)];
        for (size_t x = 0; x < width; ++x) {
            temp[y * width + x] = (float)(sum / window);
            sum += src[y * width + clamped_index((int)x + radius + 1, width)];
            sum -= src[y * width + clamped_index((int)x - radius, width)];
        }
    }
    for (size_t x = 0; x < width; ++x) {
        double sum = 0;
        for (int k = -radius; k <= radius; ++k) sum += temp[clamped_index(k, height) * width + x];
        for (size_t y = 0; y < height; ++y) {
            dst[y * width + x] = (float)(sum / window);
            sum += temp[clamped_index((int)y + radius + 1, height) * width + x];
            sum -= temp[clamped_index((int)y - radius, height) * width + x];
        }
    }
    free(temp);
    return 1;
}

static int effects_radius(double base, double scale) {
    double radius = base * (scale > 0 ? scale : 1);
    if (radius < 1) radius = 1;
    if (radius > 64) radius = 64;
    return (int)lround(radius);
}

static double detail_radius(double slider, double scale) {
    double base = 0.5 + (slider / 100.0) * 2.5;
    double radius = base * (scale > 0 ? scale : 1);
    if (radius < 0.5) radius = 0.5;
    if (radius > 64) radius = 64;
    return radius;
}

static float sharpen_edge_at(const float *luma, size_t width, size_t height, size_t x, size_t y, int radius) {
    if (radius < 1) radius = 1;
    float center = luma[y * width + x];
    float sum = 0;
    int count = 0;
    for (int dy = -radius; dy <= radius; dy += radius) {
        for (int dx = -radius; dx <= radius; dx += radius) {
            if (dx == 0 && dy == 0) continue;
            long sx = (long)x + dx, sy = (long)y + dy;
            if (sx < 0 || sy < 0 || (size_t)sx >= width || (size_t)sy >= height) continue;
            sum += fabsf(luma[sy * width + sx] - center);
            count++;
        }
    }
    return count ? sum / count : 0;
}

void adjust_camera_raw_sharpen_mask_overlay(uint8_t *rgba, size_t width, size_t height, size_t stride,
                                            double sharpenRadius, double sharpenDetail, double sharpenMasking, double scale) {
    if (width == 0 || height == 0) return;
    size_t count = width * height;
    float *luma = malloc(count * sizeof(float));
    if (!luma) return;
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) { luma[y * width + x] = 0; continue; }
            double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
            luma[y * width + x] = (float)rec709(r, g, b);
        }
    }
    int radius = effects_radius(detail_radius(sharpenRadius, scale), 1);
    double threshold = (sharpenMasking / 100.0) * 0.35;
    double detailBoost = 0.5 + sharpenDetail / 100.0;
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            float edge = sharpen_edge_at(luma, width, height, x, y, radius);
            double mask = camera_clamp((edge * detailBoost - threshold) / fmax(0.04, 0.35 - threshold * 0.5));
            uint8_t gray = (uint8_t)lround(mask * alpha);
            p[0] = p[1] = p[2] = gray;
        }
    }
    free(luma);
}

void adjust_camera_raw_detail(uint8_t *rgba, size_t width, size_t height, size_t stride,
                              double sharpenAmount, double sharpenRadius, double sharpenDetail, double sharpenMasking,
                              double noiseLuminance, double noiseLuminanceDetail, double noiseLuminanceContrast,
                              double noiseColor, double noiseColorDetail, double noiseColorSmoothness, double scale) {
    if (width == 0 || height == 0) return;
    if (sharpenAmount == 0 && noiseLuminance == 0 && noiseColor == 0) return;
    size_t count = width * height;
    float *luma = malloc(count * sizeof(float));
    float *work = malloc(count * sizeof(float));
    if (!luma || !work) { free(luma); free(work); return; }
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) { luma[y * width + x] = 0; continue; }
            double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
            luma[y * width + x] = (float)rec709(r, g, b);
        }
    }
    if (noiseLuminance > 0) {
        int radius = effects_radius(1.0 + noiseLuminance / 50.0, scale);
        if (!box_blur_plane(luma, work, width, height, radius)) { free(luma); free(work); return; }
        double strength = noiseLuminance / 100.0;
        double preserve = noiseLuminanceDetail / 100.0;
        double contrast = noiseLuminanceContrast / 100.0;
        for (size_t y = 0; y < height; ++y) {
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) continue;
                size_t index = y * width + x;
                float edge = sharpen_edge_at(luma, width, height, x, y, 1);
                double local = strength * (1.0 - preserve * fmin(1.0, edge * 6.0));
                float blurred = work[index];
                float target = (float)(luma[index] * (1.0 - local) + blurred * local);
                if (contrast != 0) target = (float)(target + contrast * 0.25 * (luma[index] - blurred));
                luma[index] = target;
                double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
                scale_luminance(&r, &g, &b, target);
                write_premultiplied(p, r, g, b, alpha);
            }
        }
    }
    if (noiseColor > 0) {
        // Color noise is speckle of random hue over the picture's own color, in blotches a few pixels wide. Each pixel
        // keeps its brightness and takes the color of the area around it: its two color differences from its
        // brightness, red and blue, are blurred and put back over the brightness unchanged. Blurring saturation
        // alone kept every speck's own hue, so the speckle stayed.
        double strength = noiseColor / 100.0;
        int radius = effects_radius(1.5 + strength * 4.0 * (0.5 + noiseColorSmoothness / 100.0), scale);
        float *planes = malloc(count * sizeof(float) * 6);
        if (!planes) { free(luma); free(work); return; }
        // Red and blue differences and coverage, then the same blurred. Each pixel counts by its alpha, so clear
        // pixels add no color of their own and don't pull the colors beside them toward gray.
        float *red = planes, *blue = planes + count, *weight = planes + 2 * count;
        float *redBlur = planes + 3 * count, *blueBlur = planes + 4 * count, *weightBlur = planes + 5 * count;
        for (size_t y = 0; y < height; ++y) {
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                size_t index = y * width + x;
                double alpha = p[3];
                if (!alpha) { red[index] = 0; blue[index] = 0; weight[index] = 0; continue; }
                double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
                double luminance = rec709(r, g, b), coverage = alpha / 255.0;
                red[index] = (float)((r - luminance) * coverage);
                blue[index] = (float)((b - luminance) * coverage);
                weight[index] = (float)coverage;
            }
        }
        if (!box_blur_plane(red, redBlur, width, height, radius) || !box_blur_plane(blue, blueBlur, width, height, radius)
            || !box_blur_plane(weight, weightBlur, width, height, radius)) {
            free(planes); free(luma); free(work); return;
        }
        for (size_t i = 0; i < count; ++i) {
            if (weightBlur[i] > 1e-6f) { redBlur[i] /= weightBlur[i]; blueBlur[i] /= weightBlur[i]; }
        }
        // Color Detail keeps real color edges: where the smoothed color itself changes across a blur's width. Grain
        // doesn't count, as it did when each pixel was compared with its own blur.
        double preserve = noiseColorDetail / 100.0;
        size_t reach = (size_t)radius;
        for (size_t y = 0; y < height; ++y) {
            uint8_t *row = rgba + y * stride;
            size_t up = y >= reach ? y - reach : 0, down = y + reach < height ? y + reach : height - 1;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) continue;
                size_t index = y * width + x;
                size_t left = x >= reach ? x - reach : 0, right = x + reach < width ? x + reach : width - 1;
                double dx = fabs(redBlur[y * width + right] - redBlur[y * width + left]) + fabs(blueBlur[y * width + right] - blueBlur[y * width + left]);
                double dy = fabs(redBlur[down * width + x] - redBlur[up * width + x]) + fabs(blueBlur[down * width + x] - blueBlur[up * width + x]);
                double local = strength * (1.0 - preserve * fmin(1.0, (dx + dy) * 3.0));
                double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
                double luminance = rec709(r, g, b);
                double redDiff = (r - luminance) + (redBlur[index] - (r - luminance)) * local;
                double blueDiff = (b - luminance) + (blueBlur[index] - (b - luminance)) * local;
                r = luminance + redDiff;
                b = luminance + blueDiff;
                // Green follows from the brightness kept and the new red and blue.
                g = (luminance - 0.2126 * r - 0.0722 * b) / 0.7152;
                write_premultiplied(p, fmin(1.0, fmax(0.0, r)), fmin(1.0, fmax(0.0, g)), fmin(1.0, fmax(0.0, b)), alpha);
            }
        }
        free(planes);
    }
    if (sharpenAmount > 0) {
        for (size_t y = 0; y < height; ++y) {
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) continue;
                double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
                luma[y * width + x] = (float)rec709(r, g, b);
            }
        }
        int radius = effects_radius(detail_radius(sharpenRadius, scale), 1);
        if (!box_blur_plane(luma, work, width, height, radius)) { free(luma); free(work); return; }
        double amount = sharpenAmount / 100.0;
        double detailMix = sharpenDetail / 100.0;
        double threshold = (sharpenMasking / 100.0) * 0.35;
        for (size_t y = 0; y < height; ++y) {
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) continue;
                size_t index = y * width + x;
                float edge = sharpen_edge_at(luma, width, height, x, y, radius);
                double mask = camera_clamp((edge * (0.5 + detailMix) - threshold) / fmax(0.04, 0.35 - threshold * 0.5));
                double high = luma[index] - work[index];
                double sharpened = camera_clamp(luma[index] + high * amount * mask * (0.5 + detailMix));
                double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
                scale_luminance(&r, &g, &b, sharpened);
                write_premultiplied(p, r, g, b, alpha);
            }
        }
    }
    free(luma);
    free(work);
}

// Windows checked variants: same math; report allocation failures and poll cancellation.
// Windows checked path receives finite byte colors and validated parameters.
// These scalar helpers avoid CRT calls per component without changing rounding:
// compare the fractional part instead of adding .5 (which can round a value
// just below a half-integer upwards). Original source helpers above are intact.
static double detail_min(double a, double b) { return a < b ? a : b; }
static double detail_max(double a, double b) { return a > b ? a : b; }
static uint8_t detail_quantize(double value, double alpha) {
    if (value <= 0) return 0;
    if (value >= alpha) return (uint8_t)alpha;
    int whole = (int)value;
    return (uint8_t)(whole + (value - whole >= 0.5 ? 1 : 0));
}
static void detail_write(uint8_t *p, double r, double g, double b, double alpha) {
    p[0] = detail_quantize(r * alpha, alpha);
    p[1] = detail_quantize(g * alpha, alpha);
    p[2] = detail_quantize(b * alpha, alpha);
}

static int detail_blur_checked(const float *src, float *dst, size_t width, size_t height, int radius, CameraRawDetailCancel canceled, void *context) {
    if (radius < 1) {
        memcpy(dst, src, width * height * sizeof(float));
        return 1;
    }
    float *temp = malloc(width * height * sizeof(float));
    if (!temp) return 0;
    int window = radius * 2 + 1;
    for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(temp); return 0; }
        double sum = 0;
        for (int k = -radius; k <= radius; ++k) sum += src[y * width + clamped_index(k, width)];
        for (size_t x = 0; x < width; ++x) {
            temp[y * width + x] = (float)(sum / window);
            sum += src[y * width + clamped_index((int)x + radius + 1, width)];
            sum -= src[y * width + clamped_index((int)x - radius, width)];
        }
    }
    for (size_t x = 0; x < width; ++x) {
        if (canceled && canceled(context)) { free(temp); return 0; }
        double sum = 0;
        for (int k = -radius; k <= radius; ++k) sum += temp[clamped_index(k, height) * width + x];
        for (size_t y = 0; y < height; ++y) {
            dst[y * width + x] = (float)(sum / window);
            sum += temp[clamped_index((int)y + radius + 1, height) * width + x];
            sum -= temp[clamped_index((int)y - radius, height) * width + x];
        }
    }
    free(temp);
    return 1;
}

// Windows adaptation: the three independent color-noise planes can be
// blurred concurrently without changing their arithmetic or pixel results.
typedef struct DetailBlurJob {const float *src; float *dst; size_t width, height; int radius; CameraRawDetailCancel canceled; void *context; int ok;} DetailBlurJob;
static DWORD WINAPI detail_blur_worker(LPVOID arg) {DetailBlurJob *job = (DetailBlurJob *)arg; job->ok = detail_blur_checked(job->src, job->dst, job->width, job->height, job->radius, job->canceled, job->context); return 0;}
static int detail_blur_color_planes(const float *red, float *redBlur, const float *blue, float *blueBlur, const float *weight, float *weightBlur, size_t width, size_t height, int radius, CameraRawDetailCancel canceled, void *context) {
    DetailBlurJob jobs[3] = {{red,redBlur,width,height,radius,canceled,context,0},{blue,blueBlur,width,height,radius,canceled,context,0},{weight,weightBlur,width,height,radius,canceled,context,0}};
    HANDLE a = CreateThread(NULL,0,detail_blur_worker,&jobs[0],0,NULL), b = CreateThread(NULL,0,detail_blur_worker,&jobs[1],0,NULL);
    if (!a) detail_blur_worker(&jobs[0]); if (!b) detail_blur_worker(&jobs[1]); detail_blur_worker(&jobs[2]);
    if (a) {WaitForSingleObject(a,INFINITE);CloseHandle(a);} if (b) {WaitForSingleObject(b,INFINITE);CloseHandle(b);}
    return jobs[0].ok && jobs[1].ok && jobs[2].ok;
}

int adjust_camera_raw_sharpen_mask_overlay_checked(uint8_t *rgba, size_t width, size_t height, size_t stride,
                                            double sharpenRadius, double sharpenDetail, double sharpenMasking, double scale, CameraRawDetailCancel canceled, void *context) {
    if (width == 0 || height == 0) return 1;
    size_t count = width * height;
    float *luma = malloc(count * sizeof(float));
    if (!luma) return 0;
    for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(luma); return 0; }
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) { luma[y * width + x] = 0; continue; }
            double r = detail_min(1.0, p[0] / alpha), g = detail_min(1.0, p[1] / alpha), b = detail_min(1.0, p[2] / alpha);
            luma[y * width + x] = (float)rec709(r, g, b);
        }
    }
    int radius = effects_radius(detail_radius(sharpenRadius, scale), 1);
    double threshold = (sharpenMasking / 100.0) * 0.35;
    double detailBoost = 0.5 + sharpenDetail / 100.0;
    for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(luma); return 0; }
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            float edge = sharpen_edge_at(luma, width, height, x, y, radius);
            double mask = camera_clamp((edge * detailBoost - threshold) / detail_max(0.04, 0.35 - threshold * 0.5));
            uint8_t gray = detail_quantize(mask * alpha, alpha);
            p[0] = p[1] = p[2] = gray;
        }
    }
    free(luma);
    return 1;
}

int adjust_camera_raw_detail_checked(uint8_t *rgba, size_t width, size_t height, size_t stride,
                              double sharpenAmount, double sharpenRadius, double sharpenDetail, double sharpenMasking,
                              double noiseLuminance, double noiseLuminanceDetail, double noiseLuminanceContrast,
                              double noiseColor, double noiseColorDetail, double noiseColorSmoothness, double scale, CameraRawDetailCancel canceled, void *context) {
    if (width == 0 || height == 0) return 1;
    if (sharpenAmount == 0 && noiseLuminance == 0 && noiseColor == 0) return 1;
    size_t count = width * height;
    float *planes = NULL;
    float *luma = malloc(count * sizeof(float));
    float *work = malloc(count * sizeof(float));
    if (!luma || !work) { free(luma); free(work); return 0; }
    for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(planes); free(luma); free(work); return 0; }
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) { luma[y * width + x] = 0; continue; }
            double r = detail_min(1.0, p[0] / alpha), g = detail_min(1.0, p[1] / alpha), b = detail_min(1.0, p[2] / alpha);
            luma[y * width + x] = (float)rec709(r, g, b);
        }
    }
    if (noiseLuminance > 0) {
        int radius = effects_radius(1.0 + noiseLuminance / 50.0, scale);
        if (!detail_blur_checked(luma, work, width, height, radius, canceled, context)) { free(luma); free(work); return 0; }
        double strength = noiseLuminance / 100.0;
        double preserve = noiseLuminanceDetail / 100.0;
        double contrast = noiseLuminanceContrast / 100.0;
        for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(planes); free(luma); free(work); return 0; }
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) continue;
                size_t index = y * width + x;
                float edge = sharpen_edge_at(luma, width, height, x, y, 1);
                double local = strength * (1.0 - preserve * detail_min(1.0, edge * 6.0));
                float blurred = work[index];
                float target = (float)(luma[index] * (1.0 - local) + blurred * local);
                if (contrast != 0) target = (float)(target + contrast * 0.25 * (luma[index] - blurred));
                luma[index] = target;
                double r = detail_min(1.0, p[0] / alpha), g = detail_min(1.0, p[1] / alpha), b = detail_min(1.0, p[2] / alpha);
                scale_luminance(&r, &g, &b, target);
                detail_write(p, r, g, b, alpha);
            }
        }
    }
    if (noiseColor > 0) {
        // Color noise is speckle of random hue over the picture's own color, in blotches a few pixels wide. Each pixel
        // keeps its brightness and takes the color of the area around it: its two color differences from its
        // brightness, red and blue, are blurred and put back over the brightness unchanged. Blurring saturation
        // alone kept every speck's own hue, so the speckle stayed.
        double strength = noiseColor / 100.0;
        int radius = effects_radius(1.5 + strength * 4.0 * (0.5 + noiseColorSmoothness / 100.0), scale);
        planes = malloc(count * sizeof(float) * 6);
        if (!planes) { free(luma); free(work); return 0; }
        // Red and blue differences and coverage, then the same blurred. Each pixel counts by its alpha, so clear
        // pixels add no color of their own and don't pull the colors beside them toward gray.
        float *red = planes, *blue = planes + count, *weight = planes + 2 * count;
        float *redBlur = planes + 3 * count, *blueBlur = planes + 4 * count, *weightBlur = planes + 5 * count;
        for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(planes); free(luma); free(work); return 0; }
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                size_t index = y * width + x;
                double alpha = p[3];
                if (!alpha) { red[index] = 0; blue[index] = 0; weight[index] = 0; continue; }
                double r = detail_min(1.0, p[0] / alpha), g = detail_min(1.0, p[1] / alpha), b = detail_min(1.0, p[2] / alpha);
                double luminance = rec709(r, g, b), coverage = alpha / 255.0;
                red[index] = (float)((r - luminance) * coverage);
                blue[index] = (float)((b - luminance) * coverage);
                weight[index] = (float)coverage;
            }
        }
        if (!detail_blur_color_planes(red, redBlur, blue, blueBlur, weight, weightBlur, width, height, radius, canceled, context)) {
            free(planes); planes = NULL; free(luma); free(work); return 0;
        }
        for (size_t i = 0; i < count; ++i) {
            if ((i & 4095) == 0 && canceled && canceled(context)) { free(planes); free(luma); free(work); return 0; }
            if (weightBlur[i] > 1e-6f) { redBlur[i] /= weightBlur[i]; blueBlur[i] /= weightBlur[i]; }
        }
        // Color Detail keeps real color edges: where the smoothed color itself changes across a blur's width. Grain
        // doesn't count, as it did when each pixel was compared with its own blur.
        double preserve = noiseColorDetail / 100.0;
        size_t reach = (size_t)radius;
        for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(planes); free(luma); free(work); return 0; }
            uint8_t *row = rgba + y * stride;
            size_t up = y >= reach ? y - reach : 0, down = y + reach < height ? y + reach : height - 1;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) continue;
                size_t index = y * width + x;
                size_t left = x >= reach ? x - reach : 0, right = x + reach < width ? x + reach : width - 1;
                double dx = fabs(redBlur[y * width + right] - redBlur[y * width + left]) + fabs(blueBlur[y * width + right] - blueBlur[y * width + left]);
                double dy = fabs(redBlur[down * width + x] - redBlur[up * width + x]) + fabs(blueBlur[down * width + x] - blueBlur[up * width + x]);
                double local = strength * (1.0 - preserve * detail_min(1.0, (dx + dy) * 3.0));
                double r = detail_min(1.0, p[0] / alpha), g = detail_min(1.0, p[1] / alpha), b = detail_min(1.0, p[2] / alpha);
                double luminance = rec709(r, g, b);
                double redDiff = (r - luminance) + (redBlur[index] - (r - luminance)) * local;
                double blueDiff = (b - luminance) + (blueBlur[index] - (b - luminance)) * local;
                r = luminance + redDiff;
                b = luminance + blueDiff;
                // Green follows from the brightness kept and the new red and blue.
                g = (luminance - 0.2126 * r - 0.0722 * b) / 0.7152;
                detail_write(p, detail_min(1.0, detail_max(0.0, r)), detail_min(1.0, detail_max(0.0, g)), detail_min(1.0, detail_max(0.0, b)), alpha);
            }
        }
        free(planes); planes = NULL;
    }
    if (sharpenAmount > 0) {
        for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(planes); free(luma); free(work); return 0; }
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) continue;
                double r = detail_min(1.0, p[0] / alpha), g = detail_min(1.0, p[1] / alpha), b = detail_min(1.0, p[2] / alpha);
                luma[y * width + x] = (float)rec709(r, g, b);
            }
        }
        int radius = effects_radius(detail_radius(sharpenRadius, scale), 1);
        if (!detail_blur_checked(luma, work, width, height, radius, canceled, context)) { free(luma); free(work); return 0; }
        double amount = sharpenAmount / 100.0;
        double detailMix = sharpenDetail / 100.0;
        double threshold = (sharpenMasking / 100.0) * 0.35;
        for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(planes); free(luma); free(work); return 0; }
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) continue;
                size_t index = y * width + x;
                float edge = sharpen_edge_at(luma, width, height, x, y, radius);
                double mask = camera_clamp((edge * (0.5 + detailMix) - threshold) / detail_max(0.04, 0.35 - threshold * 0.5));
                double high = luma[index] - work[index];
                double sharpened = camera_clamp(luma[index] + high * amount * mask * (0.5 + detailMix));
                double r = detail_min(1.0, p[0] / alpha), g = detail_min(1.0, p[1] / alpha), b = detail_min(1.0, p[2] / alpha);
                scale_luminance(&r, &g, &b, sharpened);
                detail_write(p, r, g, b, alpha);
            }
        }
    }
    free(luma);
    free(work);
    return 1;
}
