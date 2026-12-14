// Extracted verbatim from AdjustPixels.c at fa41b9b (Wonder Assembly LLC, MIT).
#include "CameraRawPixels.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
static double camera_clamp(double value) {
    if (value < 0) return 0;
    if (value > 1) return 1;
    return value;
}

static double srgb_to_linear(double encoded) {
    if (encoded <= 0.04045) return encoded / 12.92;
    return pow((encoded + 0.055) / 1.055, 2.4);
}

static double linear_to_srgb(double linear) {
    if (linear <= 0) return 0;
    if (linear >= 1) return 1;
    if (linear <= 0.0031308) return linear * 12.92;
    return 1.055 * pow(linear, 1.0 / 2.4) - 0.055;
}

static double rec709(double r, double g, double b) {
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

// Moves r, g, b so their Rec. 709 luminance becomes `target`, keeping the hue. Pure black cannot
// be scaled, so a lift paints neutral light of that luminance.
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

static double tone_highlights(double y, double amount) {
    double t = camera_clamp((y - 0.5) / 0.5);
    double weight = t * t;
    if (amount >= 0) return camera_clamp(y + amount * weight * (1.0 - y));
    return camera_clamp(y + amount * weight * (y - 0.5));
}

static double tone_shadows(double y, double amount) {
    double t = camera_clamp((0.5 - y) / 0.5);
    double weight = t * t;
    if (amount >= 0) return camera_clamp(y + amount * weight * (0.5 - y));
    return camera_clamp(y + amount * weight * y);
}

// The top quarter is the white point: +1 maps 0.875 to 1, −1 pulls everything above 0.75 down to 0.75.
static double tone_whites(double y, double amount) {
    if (y <= 0.75) return y;
    return camera_clamp(0.75 + (y - 0.75) * (1.0 + amount));
}

// The bottom quarter is the black point. Negative amounts crush toward 0; positive ones lift toward 0.25.
static double tone_blacks(double y, double amount) {
    if (y >= 0.25) return y;
    return camera_clamp(0.25 + (y - 0.25) * (1.0 - amount));
}

static void vibrance_and_saturation(double *r, double *g, double *b, double vibrance, double saturation) {
    double lum = rec709(*r, *g, *b);
    double maxc = fmax(*r, fmax(*g, *b));
    double minc = fmin(*r, fmin(*g, *b));
    double chroma = maxc - minc;
    double sat = maxc <= 1e-8 ? 0 : chroma / maxc;
    double hue = 0;
    if (chroma > 1e-8) {
        if (*r >= *g && *r >= *b) hue = 60.0 * fmod((*g - *b) / chroma, 6.0);
        else if (*g >= *r && *g >= *b) hue = 60.0 * ((*b - *r) / chroma + 2.0);
        else hue = 60.0 * ((*r - *g) / chroma + 4.0);
        if (hue < 0) hue += 360.0;
    }
    double skin = 0;
    if (hue >= 10.0 && hue <= 50.0) {
        skin = hue <= 30.0 ? (hue - 10.0) / 20.0 : (50.0 - hue) / 20.0;
        skin *= camera_clamp((sat - 0.15) / 0.35);
    }
    double amount = vibrance * (1.0 - sat);
    if (vibrance > 0) amount *= 1.0 - 0.7 * skin;
    double factor = 1.0 + amount;
    *r = camera_clamp(lum + (*r - lum) * factor);
    *g = camera_clamp(lum + (*g - lum) * factor);
    *b = camera_clamp(lum + (*b - lum) * factor);
    lum = rec709(*r, *g, *b);
    factor = 1.0 + saturation;
    *r = camera_clamp(lum + (*r - lum) * factor);
    *g = camera_clamp(lum + (*g - lum) * factor);
    *b = camera_clamp(lum + (*b - lum) * factor);
}

static void write_premultiplied(uint8_t *p, double r, double g, double b, double alpha) {
    p[0] = (uint8_t)fmin(alpha, fmax(0.0, round(r * alpha)));
    p[1] = (uint8_t)fmin(alpha, fmax(0.0, round(g * alpha)));
    p[2] = (uint8_t)fmin(alpha, fmax(0.0, round(b * alpha)));
}

void adjust_camera_raw(uint8_t *rgba, size_t width, size_t height, size_t stride,
                       double redGain, double greenGain, double blueGain, double exposure, double contrast,
                       double highlights, double shadows, double whites, double blacks,
                       double vibrance, double saturation, int clipping) {
    double light = exp2(exposure);
    double contrastScale = 1.0 + contrast / 100.0;
    double highlightAmount = highlights / 100.0;
    double shadowAmount = shadows / 100.0;
    double whiteAmount = whites / 100.0;
    double blackAmount = blacks / 100.0;
    double vibranceAmount = vibrance / 100.0;
    double saturationAmount = saturation / 100.0;
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            double r = fmin(255.0, p[0] * 255.0 / alpha) / 255.0;
            double g = fmin(255.0, p[1] * 255.0 / alpha) / 255.0;
            double b = fmin(255.0, p[2] * 255.0 / alpha) / 255.0;
            r = camera_clamp(srgb_to_linear(r) * redGain * light);
            g = camera_clamp(srgb_to_linear(g) * greenGain * light);
            b = camera_clamp(srgb_to_linear(b) * blueGain * light);
            r = camera_clamp(0.5 + (linear_to_srgb(r) - 0.5) * contrastScale);
            g = camera_clamp(0.5 + (linear_to_srgb(g) - 0.5) * contrastScale);
            b = camera_clamp(0.5 + (linear_to_srgb(b) - 0.5) * contrastScale);
            scale_luminance(&r, &g, &b, tone_highlights(rec709(r, g, b), highlightAmount));
            scale_luminance(&r, &g, &b, tone_shadows(rec709(r, g, b), shadowAmount));
            scale_luminance(&r, &g, &b, tone_whites(rec709(r, g, b), whiteAmount));
            scale_luminance(&r, &g, &b, tone_blacks(rec709(r, g, b), blackAmount));
            vibrance_and_saturation(&r, &g, &b, vibranceAmount, saturationAmount);
            if (clipping == 1) {
                int rc = r >= 254.5 / 255.0, gc = g >= 254.5 / 255.0, bc = b >= 254.5 / 255.0;
                r = rc ? 1 : 0;
                g = gc ? 1 : 0;
                b = bc ? 1 : 0;
            } else if (clipping == 2) {
                int rc = r <= 0.5 / 255.0, gc = g <= 0.5 / 255.0, bc = b <= 0.5 / 255.0;
                if (rc || gc || bc) {
                    r = rc ? 0 : 1;
                    g = gc ? 0 : 1;
                    b = bc ? 0 : 1;
                } else {
                    r = g = b = 1;
                }
            }
            write_premultiplied(p, r, g, b, alpha);
        }
    }
}


// Source effects math; checked allocation/cancellation is the Windows adapter.
static size_t clamped_index(int index, size_t limit) {
    if (index < 0) return 0;
    if ((size_t)index >= limit) return limit - 1;
    return (size_t)index;
}

// Edge-clamped box blur. `dst` may not alias `src`. Returns 0 when the temporary row buffer cannot be allocated.
static int camera_effects_blur(const float *src, float *dst, size_t width, size_t height, int radius, CameraRawCancel canceled, void *context) {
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

static int effects_radius(double base, double scale) {
    double radius = base * (scale > 0 ? scale : 1);
    if (radius < 1) radius = 1;
    if (radius > 64) radius = 64;
    return (int)lround(radius);
}

static void effects_dehaze(double *r, double *g, double *b, double amount) {
    double d = amount / 100.0;
    double y = rec709(*r, *g, *b);
    double contrast = 1.0 + 0.8 * d;
    double pivot = 0.45 - 0.1 * (d > 0 ? d : 0);
    double y2 = camera_clamp(pivot + (y - 0.45) * contrast);
    if (d < 0) y2 = camera_clamp(y2 + (-d) * (1.0 - y2) * 0.45);
    else y2 = camera_clamp(y2 - d * fmax(0.0, 0.4 - y2));
    scale_luminance(r, g, b, y2);
    y2 = rec709(*r, *g, *b);
    double sat = 1.0 + 0.7 * d;
    *r = camera_clamp(y2 + (*r - y2) * sat);
    *g = camera_clamp(y2 + (*g - y2) * sat);
    *b = camera_clamp(y2 + (*b - y2) * sat);
}

/// The vignette's strength at a point `px`, `py` of a `width` × `height` frame (0 at its middle, 1 past its edges).
static double vignette_mask_at(double px, double py, double width, double height,
                               double midpoint, double roundness, double feather) {
    double nx = px / width * 2.0 - 1.0;
    double ny = py / height * 2.0 - 1.0;
    double square = fmax(fabs(nx), fabs(ny));
    double circle = hypot(nx, ny) / sqrt(2.0);
    double shape = (1.0 - roundness / 100.0) * 0.5;
    double dist = circle + (square - circle) * shape;
    double start = (midpoint / 100.0) * 0.85;
    double soft = feather / 100.0;
    if (soft < 0.05) soft = 0.05;
    double t = (dist - start) / soft;
    t = camera_clamp(t);
    return t * t * (3.0 - 2.0 * t);
}

static double vignette_mask(size_t x, size_t y, size_t width, size_t height,
                            double midpoint, double roundness, double feather) {
    return vignette_mask_at((double)x + 0.5, (double)y + 0.5, (double)width, (double)height, midpoint, roundness, feather);
}

static void effects_vignette(double *r, double *g, double *b, size_t x, size_t y, size_t width, size_t height,
                             double amount, double midpoint, double roundness, double feather, double highlights,
                             int style) {
    if (amount == 0 || width == 0 || height == 0) return;
    double mask = vignette_mask(x, y, width, height, midpoint, roundness, feather);
    double effect = (amount / 100.0) * mask;
    // Highlight Priority eases a darkening vignette off bright pixels. The other styles do not.
    if (effect < 0 && style == 0) {
        double bright = camera_clamp((rec709(*r, *g, *b) - 0.45) / 0.55);
        effect *= 1.0 - (highlights / 100.0) * bright;
    }
    if (effect < 0) {
        double factor = 1.0 + effect;
        *r *= factor; *g *= factor; *b *= factor;
    } else if (effect > 0) {
        *r = *r + (1.0 - *r) * effect;
        *g = *g + (1.0 - *g) * effect;
        *b = *b + (1.0 - *b) * effect;
    }
    if (style == 1 && mask > 0) {
        double lum = rec709(*r, *g, *b);
        double sat = 1.0 - 0.75 * mask * fabs(amount / 100.0);
        *r = camera_clamp(lum + (*r - lum) * sat);
        *g = camera_clamp(lum + (*g - lum) * sat);
        *b = camera_clamp(lum + (*b - lum) * sat);
    }
}

int camera_raw_effects_checked(uint8_t *rgba, size_t width, size_t height, size_t stride,
                               double texture, double clarity, double dehaze,
                               double glow, int glowStyle, double glowRange, double glowSpread, double glowWarmth,
                               double vignetteAmount, double vignetteMidpoint, double vignetteRoundness,
                               double vignetteFeather, double vignetteHighlights, int vignetteStyle,
                               double scale, CameraRawCancel canceled, void *context) {
    if (canceled && canceled(context)) return 0;
    if (width && (height > SIZE_MAX / width || width > SIZE_MAX / 4 || stride < width * 4 || width * height > SIZE_MAX / sizeof(float))) return 0;
    if (width == 0 || height == 0) return 1;
    if (!rgba || height > SIZE_MAX / stride) return 0;
    if (texture == 0 && clarity == 0 && dehaze == 0 && !(glow > 0) && vignetteAmount == 0) return 1;
    size_t count = width * height;
    float *luma = NULL, *fine = NULL, *coarse = NULL, *glowPlane = NULL;
    int glowRadius = 1;
    int failed = 0;
    if (texture != 0 || clarity != 0 || glow > 0) {
        luma = malloc(count * sizeof(float));
        if (!luma) return 0;
        for (size_t y = 0; y < height; ++y) {
            if (canceled && canceled(context)) { free(luma); return 0; }
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) { luma[y * width + x] = 0; continue; }
                double r = fmin(1.0, p[0] / alpha);
                double g = fmin(1.0, p[1] / alpha);
                double b = fmin(1.0, p[2] / alpha);
                luma[y * width + x] = (float)rec709(r, g, b);
            }
        }
        if (texture != 0) {
            fine = malloc(count * sizeof(float));
            if (!fine || !camera_effects_blur(luma, fine, width, height, effects_radius(1, scale), canceled, context)) failed = 1;
        }
        if (!failed && clarity != 0) {
            coarse = malloc(count * sizeof(float));
            if (!coarse || !camera_effects_blur(luma, coarse, width, height, effects_radius(4, scale), canceled, context)) failed = 1;
        }
        if (!failed && glow > 0) {
            double spread = glowSpread / 100.0;
            double base = glowStyle == 1 ? 2.0 : 5.0;
            double widened = base * (1.0 + spread);
            if (widened < 1) widened = 1;
            glowRadius = effects_radius(widened, scale);
            float threshold = (float)(0.55 + 0.4 * (glowRange / 100.0));
            glowPlane = malloc(count * sizeof(float));
            float *source = malloc(count * sizeof(float));
            if (!glowPlane || !source) failed = 1;
            else {
                float denom = 1.0f - threshold;
                if (denom < 0.05f) denom = 0.05f;
                for (size_t i = 0; i < count; ++i) {
                    if ((i & 4095) == 0 && canceled && canceled(context)) { failed = 1; break; }
                    float t = (luma[i] - threshold) / denom;
                    if (t < 0) t = 0;
                    if (t > 1) t = 1;
                    source[i] = t;
                }
                if (!failed) failed = !camera_effects_blur(source, glowPlane, width, height, glowRadius, canceled, context);
            }
            free(source);
        }
    }
    if (failed) {
        free(luma); free(fine); free(coarse); free(glowPlane);
        return 0;
    }
    double warmth = glowWarmth / 100.0;
    double glowRed, glowGreen, glowBlue, glowGain;
    if (glowStyle == 2) {
        // Halation's fringe is red. Warmth pushes it further that way, rather than toward yellow or blue.
        glowRed = 1;
        glowGreen = 0.35 - 0.3 * warmth;
        glowBlue = 0.2 - 0.2 * warmth;
        glowGain = 1;
    } else {
        glowRed = 0.75 + 0.25 * warmth;
        glowGreen = 0.6 + 0.2 * warmth;
        glowBlue = 0.75 - 0.6 * warmth;
        glowGain = glowStyle == 1 ? 1.4 : 1;
    }
    for (size_t y = 0; y < height; ++y) {
        if (canceled && canceled(context)) { free(luma); free(fine); free(coarse); free(glowPlane); return 0; }
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            size_t index = y * width + x;
            double r = fmin(1.0, p[0] / alpha);
            double g = fmin(1.0, p[1] / alpha);
            double b = fmin(1.0, p[2] / alpha);
            if (fine || coarse) {
                double tone = rec709(r, g, b);
                double detail = 0;
                if (fine) detail += (texture / 100.0) * (tone - fine[index]);
                if (coarse) detail += (clarity / 100.0) * (tone - coarse[index]);
                if (detail != 0) scale_luminance(&r, &g, &b, camera_clamp(tone + detail));
            }
            if (dehaze != 0) effects_dehaze(&r, &g, &b, dehaze);
            if (glowPlane && glow > 0) {
                double add = glowPlane[index] * (glow / 100.0) * glowGain;
                r = camera_clamp(r + add * glowRed);
                g = camera_clamp(g + add * glowGreen);
                b = camera_clamp(b + add * glowBlue);
            }
            effects_vignette(&r, &g, &b, x, y, width, height, vignetteAmount, vignetteMidpoint, vignetteRoundness,
                             vignetteFeather, vignetteHighlights, vignetteStyle);
            write_premultiplied(p, r, g, b, alpha);
        }
    }
    free(luma);
    free(fine);
    free(coarse);
    free(glowPlane);
    return 1;
}

