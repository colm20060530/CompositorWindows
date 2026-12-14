// MIT / Wonder Assembly LLC. Windows finite-domain adapters generated from
// pinned CameraRawPixels.c and CameraRawColorPixels.c; originals stay in vendor/.
// Finite comparisons and byte rounding replace general CRT calls; no fast-math or LUT approximation.
namespace rawfastbasic {
static inline double finiteMin(double a,double b){return a<b?a:b;}
static inline double finiteMax(double a,double b){return a>b?a:b;}
// Extracted verbatim from AdjustPixels.c at fa41b9b (Wonder Assembly LLC, MIT).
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
    double maxc = finiteMax(*r, finiteMax(*g, *b));
    double minc = finiteMin(*r, finiteMin(*g, *b));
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
    const double rgb[3]={r,g,b};for(int c=0;c<3;++c){double v=finiteMin(alpha,finiteMax(0.,rgb[c]*alpha));int n=int(v);p[c]=uint8_t(n+(v-n>=.5));}
}

inline void adjust_camera_raw(uint8_t *rgba, size_t width, size_t height, size_t stride,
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
            double r = finiteMin(255.0, p[0] * 255.0 / alpha) / 255.0;
            double g = finiteMin(255.0, p[1] * 255.0 / alpha) / 255.0;
            double b = finiteMin(255.0, p[2] * 255.0 / alpha) / 255.0;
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
    float *temp = (float*)malloc(width * height * sizeof(float));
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
    else y2 = camera_clamp(y2 - d * finiteMax(0.0, 0.4 - y2));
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
    double square = finiteMax(fabs(nx), fabs(ny));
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

inline int camera_raw_effects_checked(uint8_t *rgba, size_t width, size_t height, size_t stride,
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
        luma = (float*)malloc(count * sizeof(float));
        if (!luma) return 0;
        for (size_t y = 0; y < height; ++y) {
            if (canceled && canceled(context)) { free(luma); return 0; }
            uint8_t *row = rgba + y * stride;
            for (size_t x = 0; x < width; ++x) {
                uint8_t *p = row + x * 4;
                double alpha = p[3];
                if (!alpha) { luma[y * width + x] = 0; continue; }
                double r = finiteMin(1.0, p[0] / alpha);
                double g = finiteMin(1.0, p[1] / alpha);
                double b = finiteMin(1.0, p[2] / alpha);
                luma[y * width + x] = (float)rec709(r, g, b);
            }
        }
        if (texture != 0) {
            fine = (float*)malloc(count * sizeof(float));
            if (!fine || !camera_effects_blur(luma, fine, width, height, effects_radius(1, scale), canceled, context)) failed = 1;
        }
        if (!failed && clarity != 0) {
            coarse = (float*)malloc(count * sizeof(float));
            if (!coarse || !camera_effects_blur(luma, coarse, width, height, effects_radius(4, scale), canceled, context)) failed = 1;
        }
        if (!failed && glow > 0) {
            double spread = glowSpread / 100.0;
            double base = glowStyle == 1 ? 2.0 : 5.0;
            double widened = base * (1.0 + spread);
            if (widened < 1) widened = 1;
            glowRadius = effects_radius(widened, scale);
            float threshold = (float)(0.55 + 0.4 * (glowRange / 100.0));
            glowPlane = (float*)malloc(count * sizeof(float));
            float *source = (float*)malloc(count * sizeof(float));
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
            double r = finiteMin(1.0, p[0] / alpha);
            double g = finiteMin(1.0, p[1] / alpha);
            double b = finiteMin(1.0, p[2] / alpha);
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

}
namespace rawfastcolor {
static inline double finiteMin(double a,double b){return a<b?a:b;}
static inline double finiteMax(double a,double b){return a>b?a:b;}
// Verbatim functions from Compositor fa41b9b AdjustPixels.c (Wonder Assembly LLC, MIT).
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
    const double rgb[3]={r,g,b};for(int c=0;c<3;++c){double v=finiteMin(alpha,finiteMax(0.,rgb[c]*alpha));int n=int(v);p[c]=uint8_t(n+(v-n>=.5));}
}

static double lut_at(const float *lut, double value) {
    double scaled = camera_clamp(value) * 255.0;
    int lo = (int)scaled;
    int hi = lo < 255 ? lo + 1 : 255;
    double t = scaled - lo;
    return lut[lo] + (lut[hi] - lut[lo]) * t;
}

static void rgb_to_hsl(double r, double g, double b, double *h, double *s, double *l) {
    double maxc = finiteMax(r, finiteMax(g, b)), minc = finiteMin(r, finiteMin(g, b));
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
inline void adjust_camera_raw_curve_color(uint8_t *rgba, size_t width, size_t height, size_t stride,
                                   const float *toneLut, const float *redLut, const float *greenLut, const float *blueLut,
                                   double refineSaturation, const float *mixer, int pointCount, const float *points,
                                   const float *grade, double blending, double balance, int visualize) {
    for (size_t y = 0; y < height; ++y) {
        uint8_t *row = rgba + y * stride;
        for (size_t x = 0; x < width; ++x) {
            uint8_t *p = row + x * 4;
            double alpha = p[3];
            if (!alpha) continue;
            double r = finiteMin(1.0, p[0] / alpha), g = finiteMin(1.0, p[1] / alpha), b = finiteMin(1.0, p[2] / alpha);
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
            double shadowW = camera_clamp((split + reach - rec709(r, g, b)) / finiteMax(0.05, reach * 2));
            double highlightW = camera_clamp((rec709(r, g, b) - (split - reach)) / finiteMax(0.05, reach * 2));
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
inline void adjust_camera_raw_calibration(uint8_t *rgba, size_t width, size_t height, size_t stride,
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
            double r = finiteMin(1.0, p[0] / alpha), g = finiteMin(1.0, p[1] / alpha), b = finiteMin(1.0, p[2] / alpha);
            double h, s, l;
            rgb_to_hsl(r, g, b, &h, &s, &l);
            if (l < 0.35 && tint != 0) {
                h += tint * 0.06;
                if (h < 0) h += 1;
                if (h >= 1) h -= 1;
            }
            double maxc = finiteMax(r, finiteMax(g, b)), minc = finiteMin(r, finiteMin(g, b));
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
}
