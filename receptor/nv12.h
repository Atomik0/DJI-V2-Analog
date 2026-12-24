// NV12 scan-out for the UI view. Rows stay RGB inside the receiver and are converted when they
// are stored: a picture row then writes 2.7 times fewer bytes, and memory is what limits it.
// BT.601, limited range.
static int g_nv = 0;                          // 1: the display plane holds NV12

static inline uint8x8_t nv_y8(uint8x8x4_t c) {
    uint16x8_t y = vmull_u8(c.val[2], vdup_n_u8(66));
    y = vmlal_u8(y, c.val[1], vdup_n_u8(129));
    y = vmlal_u8(y, c.val[0], vdup_n_u8(25));
    return vadd_u8(vrshrn_n_u16(y, 8), vdup_n_u8(16));
}

static inline uint8x8x2_t nv_uv8(uint8x8x4_t c) {
    uint16x8_t k = vdupq_n_u16(0x8080);       // 128 << 8 plus rounding
    uint16x8_t u = vmlal_u8(k, c.val[0], vdup_n_u8(112));
    u = vmlsl_u8(u, c.val[2], vdup_n_u8(38));
    u = vmlsl_u8(u, c.val[1], vdup_n_u8(74));
    uint16x8_t v = vmlal_u8(k, c.val[2], vdup_n_u8(112));
    v = vmlsl_u8(v, c.val[1], vdup_n_u8(94));
    v = vmlsl_u8(v, c.val[0], vdup_n_u8(18));
    uint8x8x2_t r = { { vshrn_n_u16(u, 8), vshrn_n_u16(v, 8) } };
    return r;
}

// n RGB pixels to n luma bytes and, if uv is not NULL, n / 2 chroma pairs. n is a multiple of 8.
static void nv_conv(uint8_t *y, uint8_t *uv, const uint32_t *s, int n) {
    for (int i = 0; i + 8 <= n; i += 8) {
        uint8x8x4_t c = vld4_u8((const uint8_t *)(s + i));
        vst1_u8(y + i, nv_y8(c));
        if (uv) {
            uint8x8x2_t q = nv_uv8(c);
            uint8x8_t u = vrshrn_n_u16(vcombine_u16(vpaddl_u8(q.val[0]), vdup_n_u16(0)), 1);
            uint8x8_t v = vrshrn_n_u16(vcombine_u16(vpaddl_u8(q.val[1]), vdup_n_u16(0)), 1);
            vst1_u8(uv + i, vzip_u8(u, v).val[0]);
        }
    }
}

// One 540-pixel picture row to 1080 luma bytes (bilinear) and 540 chroma pairs.
static void nv_expand(uint8_t *y, uint8_t *uv, const uint32_t *s) {
    static uint8_t t[VIEW_W / 2 + 24] __attribute__((aligned(16)));
    const int w = VIEW_W / 2;
    for (int i = 0; i < w; i += 8) {
        int k = i + 8 <= w ? i : w - 8;
        uint8x8x4_t c = vld4_u8((const uint8_t *)(s + k));
        vst1_u8(t + k, nv_y8(c));
        if (uv) vst2_u8(uv + 2 * k, nv_uv8(c));
    }
    t[w] = t[w - 1];
    for (int i = 0; i < w; i += 16) {
        int k = i + 16 <= w ? i : w - 16;
        uint8x16_t a = vld1q_u8(t + k);
        uint8x16x2_t z = { { a, vrhaddq_u8(a, vld1q_u8(t + k + 1)) } };
        vst2q_u8(y + 2 * k, z);
    }
}

static inline void nv_store(uint8_t *d, const uint8_t *s, int n) {
    int i = 0;
    for (; i + 64 <= n; i += 64) {
        __builtin_prefetch(d + i + 128, 1, 0);
        uint8x16_t a = vld1q_u8(s + i), b = vld1q_u8(s + i + 16), c = vld1q_u8(s + i + 32), e = vld1q_u8(s + i + 48);
        vst1q_u8(d + i, a); vst1q_u8(d + i + 16, b); vst1q_u8(d + i + 32, c); vst1q_u8(d + i + 48, e);
    }
    if (i < n) memcpy(d + i, s + i, (size_t)(n - i));
}

static inline uint8_t *nv_uvrow(uint8_t *base, int y) { return base + (size_t)FB_W * FB_H + (size_t)(y >> 1) * FB_W; }

static inline uint32_t nv_rgb(const uint8_t *base, int x, int y) {
    const uint8_t *q = base + (size_t)FB_W * FB_H + (size_t)(y >> 1) * FB_W + (x & ~1);
    int c = (base[(size_t)y * FB_W + x] - 16) * 298 + 128, u = q[0] - 128, v = q[1] - 128;
    int p[3] = { c + 516 * u, c - 100 * u - 208 * v, c + 409 * v };
    uint32_t r = 0xFF000000u;
    for (int i = 0; i < 3; i++) r |= (uint32_t)(p[i] < 0 ? 0 : p[i] > 65535 ? 255 : p[i] >> 8) << (8 * i);
    return r;
}
