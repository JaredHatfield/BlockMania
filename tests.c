#include "game.h"
#include <assert.h>
#include <stdio.h>
// Try different legal play sequences until a complete solution is witnessed.
static int solve(int mode, int l) {
  unsigned rng = 1;
  for (int trial = 0; trial < 120; trial++) {
    Game a = {0};
    challenge(&a, mode, l);
    for (int i = 0; i < 3; i++)
      assert(possible(&a, a.hand[i]));
    for (int i = 0; i < 8; i++) {
      int r = 0, c = 0;
      for (int j = 0; j < 8; j++) {
        r += !!a.board[i * 8 + j];
        c += !!a.board[j * 8 + i];
      }
      assert(r < 8 && c < 8);
    }
    for (int step = 0; step < 100; step++) {
      int best = -1;
      Game next = {0};
      for (int slot = 0; slot < 3; slot++)
        for (int i = 0; i < 64; i++) {
          if (!fits(&a, a.hand[slot], i % 8, i / 8))
            continue;
          Game b = a;
          b.slot = slot;
          b.x = i % 8;
          b.y = i / 8;
          int n = place(&b);
          if (remaining(&b, mode, l) <= 0)
            return 1;
          rng = 1664525 * rng + 1013904223;
          int value = 1000 * n + (rng >> 26);
          for (int j = 0; j < 64; j++)
            if (b.board[j]) {
              value += ((j % 8 == 0 || b.board[j - 1]) +
                        (j < 8 || b.board[j - 8]) + (j % 8 == 7) + (j >= 56)) *
                       6;
            }
          if (value > best) {
            best = value;
            next = b;
          }
        }
      if (best < 0)
        break;
      a = next;
    }
  }
  return 0;
}
#include <string.h>
// Derive every orientation independently from the base silhouettes.
static void verify_shapes(void) {
  const Shape base[] = {{1, 1, "1"},         {2, 1, "11"},     {3, 1, "111"},
                        {4, 1, "1111"},      {5, 1, "11111"},  {2, 2, "1111"},
                        {3, 3, "111111111"}, {3, 2, "111111"}, {2, 2, "1110"},
                        {3, 3, "111100100"}, {3, 2, "111010"}, {3, 2, "110011"},
                        {3, 2, "011110"}};
  int seen[30] = {0};
  assert(sizeof shapes / sizeof *shapes == 30);
  for (unsigned i = 0; i < sizeof base / sizeof *base; i++) {
    int w = base[i].w, h = base[i].h;
    char mask[10];
    strcpy(mask, base[i].cells);
    for (int r = 0; r < 4; r++) {
      int matches = 0;
      for (int j = 1; j <= 29; j++)
        if (shapes[j].w == w && shapes[j].h == h &&
            !strcmp(mask, shapes[j].cells)) {
          seen[j] = 1;
          matches++;
        }
      assert(matches == 1);
      char next[10] = {0};
      for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
          next[x * h + h - 1 - y] = mask[y * w + x];
      strcpy(mask, next);
      int tmp = w;
      w = h;
      h = tmp;
    }
  }
  for (int j = 1; j <= 29; j++)
    assert(seen[j]);
}
int main(void) {
  verify_shapes();
  Game edge = {.hand = {1, 23, 25}, .x = 7, .y = 7};
  assert(place(&edge) == 0 && edge.x == 7 && edge.y == 7);
  for (int i = 0; i < 10; i++)
    assert(place(&edge) == -1 && edge.score == 1);
  move_cursor(&edge, 0, -1);
  assert(edge.x == 7 && edge.y == 6);
  cycle(&edge, 1);
  assert(edge.x == 7 && edge.y == 6);
  move_cursor(&edge, -1, 0);
  assert(edge.x == 6 && edge.y == 6);
  int failed = 0;
  for (int mode = 1; mode <= 2; mode++)
    for (int l = 1; l <= (mode == 1 ? 24 : 366); l++)
      if (!solve(mode, l)) {
        fprintf(stderr, "unsolved %d %d\n", mode, l);
        failed++;
      }
  assert(!failed);
  Game g = {.hand = {1, 2, 3}};
  for (int i = 1; i < 8; i++)
    g.board[i] = g.board[i * 8] = 1;
  assert(place(&g) == 2 && g.score == 581 && g.slot == 1);
  assert(place(&g) == 0 && g.chain == 1);
  Game unchanged = g;
  assert(place(&g) == -1 && g.score == 583);
  assert(!memcmp(&g, &unchanged, sizeof g));
  g.x = 7;
  assert(place(&g) == 0 && g.chain);
  for (int i = 0; i < 64; i++)
    g.board[i] = 1;
  assert(!alive(&g));
  for (unsigned k = 1; k < sizeof shapes / sizeof *shapes; k++) {
    Game a = {0};
    const Shape *s = &shapes[k];
    assert(fits(&a, k, 8 - s->w, 8 - s->h) && !fits(&a, k, 9 - s->w, 0));
    assert(!s->cells[s->w * s->h]);
  }
  for (int seed = 0; seed < 500; seed++) {
    Game a = {.seed = seed};
    deal(&a);
    for (int turn = 0; turn < 250 && alive(&a); turn++) {
      if (!alive(&a))
        break;
      while (!possible(&a, a.hand[a.slot]))
        cycle(&a, 1);
      int p = 0;
      while (!fits(&a, a.hand[a.slot], p % 8, p / 8))
        p++;
      a.x = p % 8;
      a.y = p / 8;
      Game expected = a;
      expected.hand[a.slot] = draw_piece(&expected);
      assert(place(&a) >= 0);
      assert(a.x == expected.x && a.y == expected.y);
      assert(a.seed == expected.seed &&
             !memcmp(a.hand, expected.hand, sizeof a.hand));
    }
  }
}
