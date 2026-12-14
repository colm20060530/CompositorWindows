// Verbatim functions from Compositor fa41b9b AdjustPixels.c (Wonder Assembly LLC, MIT).
#include "CameraRawColorPixels.h"
#include <math.h>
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

static double lut_at(const float *lut, double value) {
    double scaled = camera_clamp(value) * 255.0;
    int lo = (int)scaled;
    int hi = lo < 255 ? lo + 1 : 255;
    double t = scaled - lo;
    return lut[lo] + (lut[hi] - lut[lo]) * t;
}

static void rgb_to_hsl(double r, double g, double b, double *h, double *s, double *l) {
    double maxc = fmax(r, fmax(g, b)), minc = fmin(r, fmin(g, b));
    *l = (maxc + minc) * 0.5;
    double d = maxc - minc;
    if (d < 1e-6) { *h = 0; *s = 0; return; }
    *s = d / (1.0 - fabs(2.0 * *l - 1.0));
    if (maxc == r) *h = fmod((g - b) / d, 6.0);
    else if (maxc == g) *h = (b - r) / d + 2.0;
    else *h = (r - g) / d + 4.0;
    *h /= 6.0;
    if (*h < 0) *h += 1;
}

static double hue_to_rgb(double p, double q, double t) {
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0 / 6) return p + (q - p) * 6 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6;
    return p;
}

static void hsl_to_rgb(double h, double s, double l, double *r, double *g, double *b) {
    if (s <= 1e-6) { *r = *g = *b = l; return; }
    double q = l < 0.5 ? l * (1 + s) : l + s - l * s;
    double p = 2 * l - q;
    *r = hue_to_rgb(p, q, h + 1.0 / 3);
    *g = hue_to_rgb(p, q, h);
    *b = hue_to_rgb(p, q, h - 1.0 / 3);
}

static double circular_distance(double a, double b) {
    double d = fabs(a - b);
    return d > 0.5 ? 1 - d : d;
}

static double point_weight(double h, double s, double l, const float *point) {
    double hueHalf = point[6] > 0.01f ? point[6] : 0.01f;
    double satHalf = point[7] > 0.01f ? point[7] : 0.01f;
    double lumHalf = point[8] > 0.01f ? point[8] : 0.01f;
    double hueW = 1 - circular_distance(h, point[0]) / hueHalf;
    double satW = 1 - fabs(s - point[1]) / satHalf;
    double lumW = 1 - fabs(l - point[2]) / lumHalf;
    if (hueW < 0 || satW < 0 || lumW < 0) return 0;
    return hueW * satW * lumW;
}

static const double mixer_centers[8] = {0, 30.0 / 360, 60.0 / 360, 120.0 / 360, 180.0 / 360, 240.0 / 360, 270.0 / 360, 300.0 / 360};
void adjust_camera_raw_curve_color(uint8_t *rgba, size_t width, size_t height, size_t stride,
                                   const float *toneLut, const float *redLut, const float *greenLut, const float *blueLut,
                                   double refineSaturation, const float *mixer, int pointCount, const float *points,
                                   const float *grade, double blending, double balance, int visualize) {
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
            // The tone curve works on red, green and blue alike, as Photoshop's does, so contrast brings color strength
            // with it. Refine Saturation below zero eases toward changing brightness alone (−100), and above zero adds
            // more color.
            double curvedR = lut_at(toneLut, r), curvedG = lut_at(toneLut, g), curvedB = lut_at(toneLut, b);
            if (refineSaturation < 0) {
                double br = r, bg = g, bb = b;
                scale_luminance(&br, &bg, &bb, lut_at(toneLut, rec709(r, g, b)));
                double k = -refineSaturation;
                curvedR += (br - curvedR) * k; curvedG += (bg - curvedG) * k; curvedB += (bb - curvedB) * k;
            } else if (refineSaturation > 0) {
                double lum = rec709(curvedR, curvedG, curvedB), factor = 1 + refineSaturation;
                curvedR = camera_clamp(lum + (curvedR - lum) * factor);
                curvedG = camera_clamp(lum + (curvedG - lum) * factor);
                curvedB = camera_clamp(lum + (curvedB - lum) * factor);
            }
            r = curvedR; g = curvedG; b = curvedB;
            r = lut_at(redLut, r); g = lut_at(greenLut, g); b = lut_at(blueLut, b);
            double h, s, l;
            rgb_to_hsl(r, g, b, &h, &s, &l);
            double sourceHue = h, sourceSat = s, sourceLum = l;
            double hueDelta = 0, satDelta = 0, lumDelta = 0, weightSum = 0;
            for (int i = 0; i < 8; ++i) {
                double dist = circular_distance(h, mixer_centers[i]);
                double w = 1 - dist / (40.0 / 360);
                if (w <= 0) continue;
                hueDelta += mixer[i] * w * (30.0 / 360);
                satDelta += mixer[8 + i] * w;
                lumDelta += mixer[16 + i] * w * 0.25;
                weightSum += w;
            }
            if (weightSum > 1) { hueDelta /= weightSum; satDelta /= weightSum; lumDelta /= weightSum; }
            h += hueDelta; if (h < 0) h += 1; if (h >= 1) h -= 1;
            s = camera_clamp(s * (1 + satDelta));
            l = camera_clamp(l + lumDelta);
            for (int i = 0; i < pointCount; ++i) {
                const float *point = points + i * 9;
                double w = point_weight(h, s, l, point);
                if (w <= 0) continue;
                h += point[3] * w * (30.0 / 360);
                s = camera_clamp(s * (1 + point[4] * w));
                l = camera_clamp(l + point[5] * w * 0.25);
            }
            if (h < 0) h += 1; if (h >= 1) h -= 1;
            hsl_to_rgb(h, s, l, &r, &g, &b);
            // Balance moves the crossover between the shadow and highlight wheels. Toward highlights
            // it has to move down, so more of the picture counts as highlight and the shadow wheel
            // loses its hold; the other sign strengthened the shadow tint it was meant to weaken.
            double split = 0.5 - balance * 0.2;
            double reach = 0.12 + blending * 0.38;
            double shadowW = camera_clamp((split + reach - rec709(r, g, b)) / fmax(0.05, reach * 2));
            double highlightW = camera_clamp((rec709(r, g, b) - (split - reach)) / fmax(0.05, reach * 2));
            double midW = camera_clamp(1 - fabs(rec709(r, g, b) - split) / (0.35 + reach));
            double sum = shadowW + midW + highlightW;
            if (sum > 1e-4) { shadowW /= sum; midW /= sum; highlightW /= sum; }
            double weights[4] = {shadowW, midW, highlightW, 1};
            for (int wheel = 0; wheel < 4; ++wheel) {
                double wh = grade[wheel * 3], ws = grade[wheel * 3 + 1], wl = grade[wheel * 3 + 2];
                double w = weights[wheel];
                if (w <= 0 || (ws <= 0 && wl == 0)) continue;
                double cr, cg, cb;
                hsl_to_rgb(wh, 1, 0.5, &cr, &cg, &cb);
                r = camera_clamp(r + (cr - 0.5) * ws * w * 0.85);
                g = camera_clamp(g + (cg - 0.5) * ws * w * 0.85);
                b = camera_clamp(b + (cb - 0.5) * ws * w * 0.85);
                if (wl != 0) scale_luminance(&r, &g, &b, camera_clamp(rec709(r, g, b) + wl * 0.25 * w));
            }
            if (visualize >= 0 && visualize < pointCount && point_weight(sourceHue, sourceSat, sourceLum, points + visualize * 9) <= 0.05) {
                r *= 0.35; g *= 0.35; b *= 0.35;
            }
            write_premultiplied(p, r, g, b, alpha);
        }
    }
}
void adjust_camera_raw_calibration(uint8_t *rgba, size_t width, size_t height, size_t stride,
                                   double shadowTint, double redHue, double redSaturation,
                                   double greenHue, double greenSaturation, double blueHue, double blueSaturation,
                                   int processVersion) {
    if (width == 0 || height == 0) return;
    double versionScale = processVersion <= 1 ? 0.55 : processVersion == 2 ? 0.65 : processVersion == 3 ? 0.75
        : processVersion == 4 ? 0.85 : processVersion == 5 ? 0.92 : 1.0;
    double tint = shadowTint / 100.0 * versionScale;
    double rh = redHue / 100.0 * (15.0 / 360.0) * versionScale;
    double rs = redSaturation / 100.0 * 0.45 * versionScale;
    double gh = greenHue / 100.0 * (15.0 / 360.0) * versionScale;
    double gs = greenSaturation / 100.0 * 0.45 * versionScale;
    double bh = blueHue / 100.0 * (15.0 / 360.0) * versionScale;
    double bs = blueSaturation / 100.0 * 0.45 * versionScale;
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            double r = fmin(1.0, p[0] / alpha), g = fmin(1.0, p[1] / alpha), b = fmin(1.0, p[2] / alpha);
            double h, s, l;
            rgb_to_hsl(r, g, b, &h, &s, &l);
            if (l < 0.35 && tint != 0) {
                h += tint * 0.06;
                if (h < 0) h += 1;
                if (h >= 1) h -= 1;
            }
            double maxc = fmax(r, fmax(g, b)), minc = fmin(r, fmin(g, b));
            if (maxc - minc > 1e-5) {
                if (r >= g && r >= b) { h += rh; s = camera_clamp(s * (1 + rs)); }
                else if (g >= r && g >= b) { h += gh; s = camera_clamp(s * (1 + gs)); }
                else { h += bh; s = camera_clamp(s * (1 + bs)); }
                if (h < 0) h += 1;
                if (h >= 1) h -= 1;
            }
            hsl_to_rgb(h, s, l, &r, &g, &b);
            write_premultiplied(p, r, g, b, alpha);
        }
    }
}
