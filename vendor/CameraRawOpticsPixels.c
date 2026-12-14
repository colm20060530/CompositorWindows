// Verbatim Compositor AdjustPixels.c fa41b9b, Wonder Assembly LLC, MIT.
#include "CameraRawOpticsPixels.h"
#include "LensPixels.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
static double camera_clamp(double value) {
    if (value < 0) return 0;
    if (value > 1) return 1;
    return value;
}

static double rec709(double r, double g, double b) {
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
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

static double pixel_hue_deg(double r, double g, double b) {
    double maxc = fmax(r, fmax(g, b)), minc = fmin(r, fmin(g, b));
    double chroma = maxc - minc;
    if (chroma < 1e-6) return 0;
    double hue;
    if (maxc == r) hue = fmod((g - b) / chroma, 6.0);
    else if (maxc == g) hue = (b - r) / chroma + 2.0;
    else hue = (r - g) / chroma + 4.0;
    hue = hue * 60.0;
    if (hue < 0) hue += 360.0;
    return hue;
}

static int hue_in_range(double hue, double low, double high) {
    if (low <= high) return hue >= low && hue <= high;
    return hue >= low || hue <= high;
}

static void optics_defringe(double *r, double *g, double *b, double purpleAmount, double purpleLow, double purpleHigh,
                            double greenAmount, double greenLow, double greenHigh) {
    double hue = pixel_hue_deg(*r, *g, *b);
    double maxc = fmax(*r, fmax(*g, *b)), minc = fmin(*r, fmin(*g, *b));
    double chroma = maxc - minc;
    if (chroma < 1e-6) return;
    double sat = chroma / maxc;
    double reduce = 0;
    if (purpleAmount > 0 && hue_in_range(hue, purpleLow, purpleHigh)) reduce = fmax(reduce, purpleAmount / 100.0);
    if (greenAmount > 0 && hue_in_range(hue, greenLow, greenHigh)) reduce = fmax(reduce, greenAmount / 100.0);
    if (reduce <= 0) return;
    double lum = rec709(*r, *g, *b);
    double factor = 1.0 - reduce * sat;
    *r = camera_clamp(lum + (*r - lum) * factor);
    *g = camera_clamp(lum + (*g - lum) * factor);
    *b = camera_clamp(lum + (*b - lum) * factor);
}

static void optics_chromatic(uint8_t *rgba, size_t width, size_t height, size_t stride, double strength) {
    if (strength <= 0) return;
    uint8_t *copy = malloc(height * stride);
    if (!copy) return;
    for (size_t y = 0; y < height; ++y) memcpy(copy + y * stride, rgba + y * stride, width * 4);
    double cx = width * 0.5, cy = height * 0.5;
    double maxR = hypot(cx, cy);
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        const uint8_t *srcRow = copy + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            double dx = x + 0.5 - cx, dy = y + 0.5 - cy;
            double radial = hypot(dx, dy) / maxR;
            double shift = strength * radial * radial * 2.5;
            int rx = (int)lround(x - shift), bx = (int)lround(x + shift);
            const uint8_t *pr = srcRow + clamped_index(rx, width) * 4;
            const uint8_t *pb = srcRow + clamped_index(bx, width) * 4;
            double g = fmin(1.0, srcRow[x * 4 + 1] / alpha);
            double r = fmin(1.0, pr[0] / fmax(1.0, pr[3]));
            double b = fmin(1.0, pb[2] / fmax(1.0, pb[3]));
            write_premultiplied(p, r, g, b, alpha);
        }
    }
    free(copy);
}

static void optics_vignette_correct(double *r, double *g, double *b, size_t x, size_t y, size_t width, size_t height,
                                    double amount, double midpoint) {
    if (amount == 0 || width == 0 || height == 0) return;
    double nx = ((double)x + 0.5) / (double)width * 2.0 - 1.0;
    double ny = ((double)y + 0.5) / (double)height * 2.0 - 1.0;
    double dist = hypot(nx, ny) / sqrt(2.0);
    double start = (midpoint / 100.0) * 0.85;
    double t = camera_clamp((dist - start) / 0.35);
    double mask = t * t * (3.0 - 2.0 * t);
    double lift = (amount / 100.0) * mask;
    if (lift > 0) {
        *r = camera_clamp(*r + (1.0 - *r) * lift);
        *g = camera_clamp(*g + (1.0 - *g) * lift);
        *b = camera_clamp(*b + (1.0 - *b) * lift);
    } else {
        double factor = 1.0 + lift;
        *r *= factor; *g *= factor; *b *= factor;
    }
}

void adjust_camera_raw_optics(uint8_t *rgba, size_t width, size_t height, size_t stride,
                              int removeChromatic, int lensProfile, double profileDistortion, double profileVignetting,
                              double distortionK, double purpleAmount, double purpleHueLow, double purpleHueHigh,
                              double greenAmount, double greenHueLow, double greenHueHigh,
                              double vignetteAmount, double vignetteMidpoint, double scale) {
    if (width == 0 || height == 0) return;
    double profileVignette = lensProfile ? profileVignetting / 100.0 : 0;
    double vignette = vignetteAmount + profileVignette * 35.0;
    if (distortionK != 0) {
        size_t bytes = height * stride;
        uint8_t *copy = malloc(bytes);
        if (!copy) return;
        memcpy(copy, rgba, bytes);
        lens_distort(copy, rgba, width, height, stride, distortionK);
        free(copy);
    }
    if (removeChromatic) optics_chromatic(rgba, width, height, stride, 0.45);
    if (purpleAmount == 0 && greenAmount == 0 && vignette == 0) return;
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
            optics_defringe(&r, &g, &b, purpleAmount, purpleHueLow, purpleHueHigh, greenAmount, greenHueLow, greenHueHigh);
            optics_vignette_correct(&r, &g, &b, x, y, width, height, vignette, vignetteMidpoint);
            write_premultiplied(p, r, g, b, alpha);
        }
    }
}

// Windows row adapters, finite byte-domain helpers; original functions above
// remain the pixel oracle. Caller owns immutable chromatic source and checks
// cancellation per row; radial distortion uses the existing LensRows adapter.
static double optics_min(double a,double b){return a<b?a:b;}
static double optics_max(double a,double b){return a>b?a:b;}
static uint8_t optics_quantize(double v,double alpha){if(v<=0)return 0;if(v>=alpha)return (uint8_t)alpha;int whole=(int)v;return (uint8_t)(whole+(v-whole>=0.5?1:0));}
static void optics_write(uint8_t *p,double r,double g,double b,double alpha){p[0]=optics_quantize(r*alpha,alpha);p[1]=optics_quantize(g*alpha,alpha);p[2]=optics_quantize(b*alpha,alpha);}
static double optics_hue(double r, double g, double b) {
    double maxc = optics_max(r, optics_max(g, b)), minc = optics_min(r, optics_min(g, b));
    double chroma = maxc - minc;
    if (chroma < 1e-6) return 0;
    double hue;
    if (maxc == r) hue = fmod((g - b) / chroma, 6.0);
    else if (maxc == g) hue = (b - r) / chroma + 2.0;
    else hue = (r - g) / chroma + 4.0;
    hue = hue * 60.0;
    if (hue < 0) hue += 360.0;
    return hue;
}
static void optics_defringe_fast(double *r, double *g, double *b, double purpleAmount, double purpleLow, double purpleHigh,
                            double greenAmount, double greenLow, double greenHigh) {
    double hue = optics_hue(*r, *g, *b);
    double maxc = optics_max(*r, optics_max(*g, *b)), minc = optics_min(*r, optics_min(*g, *b));
    double chroma = maxc - minc;
    if (chroma < 1e-6) return;
    double sat = chroma / maxc;
    double reduce = 0;
    if (purpleAmount > 0 && hue_in_range(hue, purpleLow, purpleHigh)) reduce = optics_max(reduce, purpleAmount / 100.0);
    if (greenAmount > 0 && hue_in_range(hue, greenLow, greenHigh)) reduce = optics_max(reduce, greenAmount / 100.0);
    if (reduce <= 0) return;
    double lum = rec709(*r, *g, *b);
    double factor = 1.0 - reduce * sat;
    *r = camera_clamp(lum + (*r - lum) * factor);
    *g = camera_clamp(lum + (*g - lum) * factor);
    *b = camera_clamp(lum + (*b - lum) * factor);
}
void camera_raw_optics_chromatic_rows(const uint8_t *copy,uint8_t *rgba,size_t width,size_t height,size_t stride,size_t first,size_t last){
    double strength=0.45;
    double cx = width * 0.5, cy = height * 0.5;
    double maxR = hypot(cx, cy);
    for (size_t y = first; y < last; ++y) {
        uint8_t *row = rgba + y * stride;
        const uint8_t *srcRow = copy + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            double dx = x + 0.5 - cx, dy = y + 0.5 - cy;
            double radial = hypot(dx, dy) / maxR;
            double shift = strength * radial * radial * 2.5;
            int rx = (int)lround(x - shift), bx = (int)lround(x + shift);
            const uint8_t *pr = srcRow + clamped_index(rx, width) * 4;
            const uint8_t *pb = srcRow + clamped_index(bx, width) * 4;
            double g = optics_min(1.0, srcRow[x * 4 + 1] / alpha);
            double r = optics_min(1.0, pr[0] / optics_max(1.0, pr[3]));
            double b = optics_min(1.0, pb[2] / optics_max(1.0, pb[3]));
            optics_write(p, r, g, b, alpha);
        }
    }
}
void camera_raw_optics_color_rows(uint8_t *rgba,size_t width,size_t height,size_t stride,double purpleAmount,double purpleHueLow,double purpleHueHigh,double greenAmount,double greenHueLow,double greenHueHigh,double vignette,double vignetteMidpoint,size_t first,size_t last){
    if (purpleAmount == 0 && greenAmount == 0 && vignette == 0) return;
    for (size_t y = first; y < last; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            double r = optics_min(1.0, p[0] / alpha), g = optics_min(1.0, p[1] / alpha), b = optics_min(1.0, p[2] / alpha);
            optics_defringe_fast(&r, &g, &b, purpleAmount, purpleHueLow, purpleHueHigh, greenAmount, greenHueLow, greenHueHigh);
            optics_vignette_correct(&r, &g, &b, x, y, width, height, vignette, vignetteMidpoint);
            optics_write(p, r, g, b, alpha);
        }
    }
}
