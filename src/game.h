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
    {1, 5, "11111"},     {3, 3, "111111111"}, {3, 3, "010111010"},
    {2, 2, "1001"},      {2, 2, "0110"},      {3, 3, "100010001"},
    {3, 3, "001010100"}};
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
static void clamp(Game *g) {
  const Shape *s = &shapes[g->hand[g->slot]];
  if (g->x < 0)
    g->x = 0;
  if (g->y < 0)
    g->y = 0;
  if (g->x > 8 - s->w)
    g->x = 8 - s->w;
  if (g->y > 8 - s->h)
    g->y = 8 - s->h;
}
static void cycle(Game *g, int dir) {
  do {
    g->slot = (g->slot + 3 + dir) % 3;
  } while (!g->hand[g->slot]);
  clamp(g);
}
static void deal(Game *g) {
  for (int i = 0; i < 3; i++) {
    g->seed = g->seed * 1664525u + 1013904223u;
    g->hand[i] = 1 + (g->seed >> 12) % (sizeof shapes / sizeof *shapes - 1);
  }
  g->slot = 0;
  clamp(g);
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
  g->hand[g->slot] = 0;
  if (g->hand[0] + g->hand[1] + g->hand[2])
    cycle(g, 1);
  else
    deal(g);
  return n;
}
static int goal(int l) {
  return l % 3 == 1 ? 3 + l % 9 : l % 3 == 2 ? 150 + 20 * (l % 24) : 2 + l % 8;
}
static int remaining(Game *g, int l) {
  if (l % 3 == 1)
    return goal(l) - g->lines;
  if (l % 3 == 2)
    return goal(l) - g->score;
  int stars = 0;
  for (int i = 0; i < 64; i++)
    stars += g->board[i] == 7;
  return stars;
}
static void challenge(Game *g, int mode, int l) {
  g->seed = l * 18257u + mode * 371u;
  for (int i = 0; i < (l % 3 ? 3 + l % 6 : goal(l)); i++) {
    int j = (i * 29 + l * 5) % 64;
    g->board[j] = l % 3 ? 1 + i % 6 : 7;
  }
  deal(g);
  if (!alive(g))
    g->hand[0] = 1;
}
