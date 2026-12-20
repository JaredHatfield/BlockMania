#include <stdint.h>
typedef struct {
  int w, h;
  const char *cells;
} Shape;
static const Shape shapes[] = {
    {0, 0, ""},          {1, 1, "1"},         {2, 1, "11"},
    {1, 2, "11"},        {3, 1, "111"},       {1, 3, "111"},
    {2, 2, "1111"},      {2, 2, "1110"},      {2, 2, "1101"},
    {2, 2, "1011"},      {2, 2, "0111"},      {4, 1, "1111"},
    {1, 4, "1111"},      {3, 2, "111010"},    {3, 2, "010111"},
    {3, 2, "110011"},    {3, 2, "011110"},    {3, 3, "100100111"},
    {3, 3, "001001111"}, {3, 3, "111100100"}, {3, 3, "111001001"},
    {2, 3, "111111"},    {3, 2, "111111"},    {5, 1, "11111"},
    {1, 5, "11111"},     {3, 3, "111111111"}, {2, 3, "101110"},
    {2, 3, "011101"},    {2, 3, "101101"},    {2, 3, "011110"}};
typedef struct {
  int board[64], hand[3], slot, x, y, score, chain, miss, rows, cols, lines;
  unsigned seed;
} Game;
static int fits(Game *g, int id, int x, int y) {
  const Shape *s = &shapes[id];
  if (!id || x < 0 || y < 0 || x + s->w > 8 || y + s->h > 8)
    return 0;
  for (int j = 0; j < s->h; j++)
    for (int i = 0; i < s->w; i++)
      if (s->cells[j * s->w + i] == '1' && g->board[(y + j) * 8 + x + i])
        return 0;
  return 1;
}
static int possible(Game *g, int id) {
  for (int i = 0; i < 64; i++)
    if (fits(g, id, i % 8, i / 8))
      return 1;
  return 0;
}
static int alive(Game *g) {
  return possible(g, g->hand[0]) || possible(g, g->hand[1]) ||
         possible(g, g->hand[2]);
}
// Only intentional movement changes the anchor, even after a larger piece
// becomes selected at the right or bottom edge.
static void move_cursor(Game *g, int dx, int dy) {
  const Shape *s = &shapes[g->hand[g->slot]];
  if ((dx < 0 && g->x > 0) || (dx > 0 && g->x + s->w < 8))
    g->x += dx;
  if ((dy < 0 && g->y > 0) || (dy > 0 && g->y + s->h < 8))
    g->y += dy;
}
static void cycle(Game *g, int dir) {
  do {
    g->slot = (g->slot + 3 + dir) % 3;
  } while (!g->hand[g->slot]);
}
static int draw_piece(Game *g) {
  g->seed = g->seed * 1664525u + 1013904223u;
  return 1 + (g->seed >> 12) % (sizeof shapes / sizeof *shapes - 1);
}
static void deal(Game *g) {
  for (int i = 0; i < 3; i++)
    g->hand[i] = draw_piece(g);
  g->slot = 0;
}
static int place(Game *g) {
  int id = g->hand[g->slot];
  if (!fits(g, id, g->x, g->y))
    return -1;
  const Shape *s = &shapes[id];
  for (int j = 0; j < s->h; j++)
    for (int i = 0; i < s->w; i++)
      if (s->cells[j * s->w + i] == '1') {
        g->board[(g->y + j) * 8 + g->x + i] = 1 + id % 6;
        g->score++;
      }
  int n = 0;
  g->rows = g->cols = 0;
  for (int i = 0; i < 8; i++) {
    int r = 1, c = 1;
    for (int j = 0; j < 8; j++) {
      if (!g->board[i * 8 + j])
        r = 0;
      if (!g->board[j * 8 + i])
        c = 0;
    }
    g->rows |= r << i;
    g->cols |= c << i;
    n += r + c;
  }
  if (n) {
    int left = 0;
    for (int i = 0; i < 64; i++)
      if ((g->rows >> (i / 8) | g->cols >> (i % 8)) & 1)
        g->board[i] = 0;
      else
        left += !!g->board[i];
    if (g->chain < 8)
      g->chain++;
    g->miss = 0;
    g->lines += n;
    g->score += 20 * n * n * g->chain + (!left ? 500 : 0);
  } else if (++g->miss >= 3)
    g->chain = 0;
  g->hand[g->slot] = draw_piece(g);
  cycle(g, 1);
  return n;
}
// One byte per row. Bit zero is the left edge. Keep a gap in every line.
static const uint8_t layouts[24][8] = {
    {0, 0, 0, 0, 0x81, 0xc3, 0xe7, 0xe7},
    {0, 0x18, 0x3c, 0x18, 0, 0x81, 0xc3, 0xc3},
    {0x07, 0x03, 0x01, 0, 0, 0x80, 0xc0, 0xf8},
    {0, 0x66, 0xe7, 0x7e, 0x3c, 0x18, 0, 0},
    {0x81, 0xc3, 0xe7, 0, 0, 0x18, 0x3c, 0x7e},
    {0x18, 0x18, 0x7e, 0x3c, 0x3c, 0x66, 0x42, 0},
    {0x0f, 0x07, 0x03, 0x01, 0x80, 0xc0, 0xe0, 0xf0},
    {0, 0x3c, 0x66, 0x42, 0x42, 0x66, 0x3c, 0},
    {0x18, 0x18, 0x18, 0, 0xe7, 0x7e, 0x3c, 0},
    {0xc3, 0x81, 0x18, 0x3c, 0x3c, 0x18, 0x81, 0xc3},
    {0, 0x03, 0x07, 0x0f, 0x1f, 0, 0xc0, 0xe0},
    {0x81, 0x81, 0xa5, 0xe7, 0x7e, 0x3c, 0, 0},
    {0x3c, 0x3c, 0x18, 0, 0x81, 0x99, 0xbd, 0xe7},
    {0, 0x7e, 0x66, 0x06, 0x60, 0x66, 0x7e, 0},
    {0x0e, 0x0e, 0, 0xf8, 0xf8, 0, 0x07, 0x07},
    {0x18, 0x3c, 0x66, 0xc3, 0xc3, 0x66, 0x3c, 0x18},
    {0x81, 0xc3, 0x66, 0x3c, 0, 0x3c, 0x66, 0xc3},
    {0xc3, 0xc3, 0, 0x7e, 0x7e, 0, 0xc3, 0xc3},
    {0xf0, 0xf0, 0x30, 0x33, 0xcc, 0x0c, 0x0f, 0x0f},
    {0x18, 0x18, 0x5a, 0x7e, 0, 0x81, 0xc3, 0x7e},
    {0x7c, 0x7c, 0, 0x07, 0xe0, 0, 0x3e, 0x3e},
    {0x66, 0xe7, 0x81, 0, 0x3c, 0x3c, 0x66, 0xe7},
    {0xc3, 0x81, 0x3c, 0x7e, 0x7e, 0x3c, 0x81, 0xc3},
    {0, 0x42, 0x66, 0xe7, 0xbd, 0x7e, 0x3c, 0x18}};
static int objective(int mode, int l) {
  return mode == 1 ? (l % 2 ? 2 : 0) : l % 3;
}
static int goal(int mode, int l) {
  if (mode == 1)
    return l % 2 ? 60 + 10 * l : 2 + l / 4;
  return l % 3 == 1 ? 3 + l % 9 : l % 3 == 2 ? 150 + 20 * (l % 24) : 2 + l % 8;
}
static int remaining(Game *g, int mode, int l) {
  if (objective(mode, l) == 1)
    return goal(mode, l) - g->lines;
  if (objective(mode, l) == 2)
    return goal(mode, l) - g->score;
  int stars = 0;
  for (int i = 0; i < 64; i++)
    stars += g->board[i] == 7;
  return stars;
}
static void pattern(Game *g, int index, int flip, int stars) {
  int cells[64], count = 0;
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++) {
      if (!(layouts[index][y] & (1 << x)))
        continue;
      int pos = (flip & 1 ? x * 8 + y : y * 8 + x) ^ (flip & 2 ? 7 : 0) ^
                (flip & 4 ? 56 : 0);
      cells[count++] = pos;
      g->board[pos] = 1 + (index + y / 2 + x / 4) % 6;
    }
  for (int i = 0; i < stars; i++)
    g->board[cells[(2 * i + 1) * count / (2 * stars)]] = 7;
}
// Choose a tested piece stream for each opening. Unlisted offsets are zero.
static const uint8_t offsets[2][366] = {
    {[8] = 1, [18] = 1, [20] = 1, [22] = 1},
    {[22] = 6,  [44] = 2,  [57] = 1,  [66] = 1,  [68] = 1,  [70] = 3,
     [88] = 1,  [89] = 1,  [92] = 3,  [94] = 1,  [118] = 3, [119] = 1,
     [140] = 1, [142] = 1, [143] = 1, [156] = 1, [157] = 1, [164] = 1,
     [167] = 1, [181] = 1, [188] = 1, [205] = 1, [207] = 1, [228] = 1,
     [229] = 2, [255] = 1, [257] = 1, [280] = 1, [293] = 1, [296] = 1,
     [306] = 1, [310] = 2, [327] = 1, [358] = 2},
};
static void challenge(Game *g, int mode, int l) {
  g->seed = l * 18257u + mode * 371u + offsets[mode - 1][l - 1] * 7919u;
  pattern(g, (l - 1) % 24, mode == 1 ? 0 : (l - 1) / 24 % 8,
          objective(mode, l) ? 0 : goal(mode, l));
  deal(g);
  if (mode == 1 && l == 1) {
    g->hand[0] = 6;
    g->hand[1] = 4;
    g->hand[2] = 7;
  }
}
