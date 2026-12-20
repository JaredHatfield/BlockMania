#include "game.h"
#include <assert.h>
#include <stdio.h>
// Try different legal play sequences until a complete solution is witnessed.
static int solve(int mode, int l) {
  unsigned rng = 1;
  for (int trial = 0; trial < 120; trial++) {
    Game a = {0};
    challenge(&a, mode, l);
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
          if (remaining(&b, l) <= 0)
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
int main(void) {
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
  assert(place(&g) == -1 && g.score == 583);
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
      assert(place(&a) >= 0);
    }
  }
}
