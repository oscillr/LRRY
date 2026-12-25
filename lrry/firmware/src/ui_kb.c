/* SPDX-License-Identifier: GPL-3.0-only */

#define KB_GAP 2
#define KB_BLACK_PCT 60
#define KB_RADIUS 3
#define KB_BLACK_W_NUM 2
#define KB_BLACK_W_DEN 3
#define KB_WHITE_OFF T_RAISE
#define KB_BLACK_OFF T_BASE
#define KB_ROOT T_TEXT

static void kb_draw(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t lit, uint32_t root, uint32_t octaves, uint16_t colour)
{
    static const uint8_t WHITE_SEMI[7] = {0, 2, 4, 5, 7, 9, 11};
    static const uint8_t BLACK_AFTER[5] = {0, 1, 3, 4, 5};
    static const uint8_t BLACK_SEMI[5] = {1, 3, 6, 8, 10};
    int32_t n, i, bh, bw, pitch_n;
    if (octaves < 1u) octaves = 1u;
    if (octaves > 2u) octaves = 2u;
    CV_HL(x, y - 1, w, h + 1);
    n = (int32_t)octaves * 7;
    pitch_n = w + KB_GAP;
    bh = h * KB_BLACK_PCT / 100;
    bw = (pitch_n / n - KB_GAP) * KB_BLACK_W_NUM / KB_BLACK_W_DEN;
    for (i = 0; i < n; i++) {
        uint32_t semi = (uint32_t)WHITE_SEMI[i % 7] + 12u * (uint32_t)(i / 7);
        int32_t x0 = x + i * pitch_n / n, x1 = x + (i + 1) * pitch_n / n - KB_GAP;
        uint16_t col = semi == root ? (uint16_t)KB_ROOT : ((lit >> semi) & 1u) ? colour : (uint16_t)KB_WHITE_OFF;
        cv_rrect(x0, y, x1 - x0, h, KB_RADIUS, col, T_BG);
    }
    for (i = 0; i < (int32_t)octaves * 5; i++) {
        uint32_t semi = (uint32_t)BLACK_SEMI[i % 5] + 12u * (uint32_t)(i / 5);
        int32_t wi = (int32_t)BLACK_AFTER[i % 5] + 7 * (i / 5);
        int32_t cx = x + (wi + 1) * pitch_n / n - KB_GAP / 2;
        int32_t bx = cx - bw / 2;
        uint16_t col = semi == root ? (uint16_t)KB_ROOT : ((lit >> semi) & 1u) ? colour : (uint16_t)KB_BLACK_OFF;
        cv_rrect(bx - 1, y - 1, bw + 2, bh + 2, KB_RADIUS + 1, T_BG, T_BG);
        cv_rrect(bx, y, bw, bh, KB_RADIUS, col, T_BG);
    }
}
