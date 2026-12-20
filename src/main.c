#include "art.h"
#include "game.h"
#include "version.h"
#define REG(n) (*(volatile uint16_t *)(0x04000000 + (n)))
static uint8_t frame[240 * 160] __attribute__((aligned(4)));

// Latch edges during expensive screen updates as well as VBlank.
static int held, pending;
static void poll(void) {
  int keys = (~REG(0x130)) & 1023;
  pending |= keys & ~held;
  held = keys;
}
static void copy_screen(const void *src, void *dst) {
  volatile uint32_t *dma = (volatile uint32_t *)0x040000d4;
  __asm__ volatile("" ::: "memory");
  poll();
  dma[0] = (uintptr_t)src;
  dma[1] = (uintptr_t)dst;
  dma[2] = 0x84000000 | 9600;
  __asm__ volatile("nop; nop" ::: "memory");
}
static void rect(int x, int y, int w, int h, int color) {
  poll();
  typedef uint32_t Word __attribute__((may_alias));
  unsigned fill = color * 0x01010101u;
  for (int j = 0; j < h; j++) {
    uint8_t *p = frame + (y + j) * 240 + x;
    int left = w;
    while (left && ((uintptr_t)p & 3)) {
      *p++ = color;
      left--;
    }
    while (left >= 4) {
      *(Word *)p = fill;
      p += 4;
      left -= 4;
    }
    while (left--)
      *p++ = color;
  }
}
static void label(int x, int y, const char *s, int color) {
  for (; *s; s++, x += 8)
    for (int j = 0; j < 7; j++) {
      unsigned bits = font[(*s - 32) * 7 + j];
      for (int i = 0; i < 8; i++)
        if (bits & (128 >> i))
          frame[(y + j) * 240 + x + i] = color;
    }
}
static void centered(int y, const char *s, int color) {
  int length = 0;
  while (s[length])
    length++;
  label(120 - length * 4, y, s, color);
}
typedef struct {
  Game run;
  int best, active;
} Profile;
typedef struct {
  Profile modes[3];
  int stage, puzzle;
  uint8_t stamps[46], completed, patterned;
} Player;
static Player players[4];
static int mode, puzzle;
static int state, player, tick, flash, error, back, choice, muted;
enum {
  TITLE,
  PICK,
  PLAY,
  HELP,
  PAUSE,
  OVER,
  MODE,
  WON,
  CONFIRM,
  CARD,
  EDIT,
  COLOR
};
#define profile players[player]
#define P profile.modes[mode]
#define G P.run
static char names[4][11], draft[11];
static int cursor, length, favorite[4], paint;
static const char keyboard[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.- ?";
static void name_save(int write) {
  volatile uint8_t *ram = (volatile uint8_t *)0xe000000 + player * 2048 + 1200;
  if (write)
    ram[0] = 0;
  for (int i = 0; i < 10; i++) {
    if (write)
      ram[i + 1] = names[player][i];
    else {
      uint8_t c = ram[i + 1];
      names[player][i] = ram[0] == 0x4e && c >= 32 && c < 127 ? c : 0;
    }
  }
  names[player][10] = 0;
  if (write) {
    ram[11] = favorite[player];
    ram[0] = 0x4e;
  } else
    favorite[player] = (ram[11] >= 1 && ram[11] <= 6) ? ram[11] : player + 1;
}
static int accent(void) { return 24 + 4 * (favorite[player] - 1); }
static void transfer(int write) {
  volatile uint8_t *ram = (volatile uint8_t *)0xe000000 + player * 2048;
  uint8_t *data = (uint8_t *)&profile;
  unsigned sum = 37;
  if (write)
    ram[0] = 0;
  for (unsigned i = 0; i < sizeof profile; i++) {
    if (write)
      ram[4 + i] = data[i];
    else
      data[i] = ram[4 + i];
    sum = sum * 31 + data[i];
  }
  if (write) {
    ram[1] = sum;
    ram[2] = sum >> 8;
    ram[3] = 1;
    ram[0] = 0xbc;
  } else if (ram[0] != 0xbc || ram[3] != 1 ||
             (sum & 65535) != (unsigned)(ram[1] + 256 * ram[2])) {
    for (unsigned i = 0; i < sizeof profile; i++)
      data[i] = 0;
  }
}
static int level(void) { return mode == 2 ? puzzle : profile.stage + 1; }
// Start a new game with a visible legal preview whenever possible.
static void opening_preview(void) {
  if (!alive(&G))
    return;
  while (!possible(&G, G.hand[G.slot]))
    cycle(&G, 1);
  int nearest = 1000, x = G.x, y = G.y;
  for (int j = 0; j < 8; j++)
    for (int i = 0; i < 8; i++) {
      int d = (x - i) * (x - i) + (y - j) * (y - j);
      if (d < nearest && fits(&G, G.hand[G.slot], i, j)) {
        nearest = d;
        G.x = i;
        G.y = j;
      }
    }
}
static void start(void) {
  for (unsigned i = 0; i < sizeof G; i++)
    ((uint8_t *)&G)[i] = 0;
  G.seed = REG(0x100) + tick * 7919u;
  G.x = G.y = 3;
  if (mode)
    challenge(&G, mode, level());
  else {
    if (profile.patterned)
      pattern(&G, (G.seed >> 8) % 24, G.seed % 8, 0);
    deal(&G);
    for (int i = 0; i < 3; i++)
      if (!possible(&G, G.hand[i]))
        G.hand[i] = i + 1;
  }
  if (mode == 2)
    profile.puzzle = puzzle;
  opening_preview();
  P.active = 1;
  transfer(1);
  flash = error = 0;
  state = PLAY;
}
static void sound(int pitch, int volume) {
  if (muted)
    return;
  REG(0x68) = volume | 0x80;
  REG(0x6c) = 0x8000 | pitch;
}
static void panel(int x, int y, int w, int h, int c) {
  rect(x + 2, y, w - 4, h, c);
  rect(x, y + 2, w, h - 4, c);
  rect(x + 2, y + 2, w - 4, h - 4, 0);
}
static void digits(int right, int y, int n, int c) {
  do {
    char a[] = {'0' + n % 10, 0};
    right -= 8;
    label(right, y, a, c);
    n /= 10;
  } while (n);
}
static void tile(int x, int y, int id) {
  if (id == 7) {
    tile(x, y, 4);
    rect(x + 6, y + 2, 3, 11, 5);
    rect(x + 2, y + 6, 11, 3, 5);
    rect(x + 5, y + 5, 5, 5, 21);
    return;
  }
  int c = 22 + 4 * (id - 1);
  rect(x + 1, y, 13, 15, c);
  rect(x, y + 1, 15, 13, c);
  rect(x + 1, y + 1, 13, 11, c + 1);
  rect(x + 1, y + 1, 12, 10, c + 2);
  rect(x + 2, y + 1, 10, 2, c + 3);
  rect(x + 1, y + 2, 2, 7, c + 3);
  rect(x + 2, y + 2, 3, 2, 21);
  rect(x + 10, y + 9, 2, 1, c + 3);
  rect(x + 3, y + 12, 9, 1, c + 1);
}
static void board(void) {
  panel(5, 12, 136, 136, 3);
  panel(146, 12, 89, 136, accent());
  int id = G.hand[G.slot], valid = fits(&G, id, G.x, G.y);
  const Shape *s = &shapes[id];
  for (int j = 0; j < 8; j++)
    for (int i = 0; i < 8; i++) {
      int x = 9 + 16 * i, y = 16 + 16 * j, k = G.board[j * 8 + i], a = i - G.x,
          b = j - G.y;
      rect(x, y, 15, 15, 1);
      rect(x + 1, y + 1, 13, 13, 2);
      rect(x + 2, y + 2, 12, 12, 1);
      if (k)
        tile(x, y, k);
      if (flash && ((G.rows >> j | G.cols >> i) & 1)) {
        int d = (18 - flash) / 3;
        rect(x + d, y + d, 15 - 2 * d, 15 - 2 * d, flash > 10 ? 21 : 5);
      }
      if (!flash && state == PLAY && a >= 0 && b >= 0 && a < s->w && b < s->h &&
          s->cells[b * s->w + a] == '1') {
        int c = valid ? (tick & 32 ? 4 : 6) : 7;
        for (int t = 0; t <= 12; t += 3) {
          rect(x + t, y, 3, 2, c);
          rect(x + t, y + 13, 3, 2, c);
          rect(x, y + t, 2, 3, c);
          rect(x + 13, y + t, 2, 3, c);
        }
        if (valid)
          rect(x + 4, y + 4, 7, 7, 24 + 4 * (id % 6));
        else
          for (int t = 3; t < 12; t++) {
            rect(x + t, y + t, 2, 2, 0);
            rect(x + t, y + 14 - t, 2, 2, 0);
          }
      }
    }
  // Mark the anchor even if the visible corner of the shape is empty.
  if (state == PLAY && !flash && (G.x + s->w > 8 || G.y + s->h > 8)) {
    int x = 9 + 16 * G.x, y = 16 + 16 * G.y;
    rect(x, y, 9, 2, 7);
    rect(x, y, 2, 9, 7);
    if (G.x + s->w > 8)
      rect(137, y, 2, 15, 7);
    if (G.y + s->h > 8)
      rect(x, 144, 15, 2, 7);
  }
  label(154, 20, "SCORE", 6);
  label(210, 20, "P", 4);
  digits(226, 20, player + 1, 4);
  digits(226, 32, G.score, 21);
  rect(146, 0, 89, 11, 0);
  label(151, 2, "START MENU", 4);
  label(154, 46, "BEST", 5);
  digits(226, 58, P.best, 4);
  rect(153, 70, 75, 1, 2);
  label(154, 76,
        !mode || objective(mode, level()) == 1 ? "LINES"
        : objective(mode, level()) == 2        ? "POINTS"
                                               : "STARS",
        20);
  digits(227, 76, mode && state != WON ? remaining(&G, mode, level()) : G.lines,
         4);
  label(154, 89,
        error     ? "BLOCKED"
        : G.chain ? "COMBO"
                  : "TRAY",
        error     ? 7
        : G.chain ? 5
                  : 6);
  if (G.chain && !error)
    digits(227, 89, G.chain, 5);
  for (int n = 0; n < 3; n++) {
    int h = G.hand[n], x = 151 + n * 27;
    const Shape *q = &shapes[h];
    panel(x, 103, 25, 32, n == G.slot ? 5 : 2);
    for (int j = 0; j < q->h; j++)
      for (int i = 0; i < q->w; i++)
        if (q->cells[j * q->w + i] == '1') {
          int scale = q->w > 4 ? 4 : q->w == 4 || q->h > 4 ? 5 : 7;
          int xx = x + (26 - scale * q->w) / 2 + i * scale,
              yy = 119 - scale * q->h / 2 + j * scale;
          int c = 22 + 4 * (h % 6);
          rect(xx, yy, scale - 1, scale - 1, c + 1);
          rect(xx, yy, scale - 2, scale - 2, c + 2);
          rect(xx, yy, scale - 2, 1, c + 3);
          rect(xx, yy, 1, 2, 21);
        }
  }
}
static int demo, lesson, album, titleChoice, guideChoice;
static void arrows(int y) {
  for (int j = -4; j <= 4; j++) {
    int w = 5 - (j < 0 ? -j : j);
    rect(23 - w, y + j, w, 1, 5);
    rect(217, y + j, w, 1, 5);
  }
  label(29, y - 3, "L", 6);
  label(203, y - 3, "R", 6);
}
static void guide(void) {
  static const char *heading[] = {"PICK A PIECE", "MOVE AND PLACE",
                                  "CLEAR A LINE", "BUILD A COMBO", "ADVENTURE"};
  static const char *tips[][5] = {
      {"B OR L AND R", "CYCLE THROUGH", "THREE PIECES.", "EACH PIECE",
       "STAYS FIXED."},
      {"D PAD TO MOVE.", "A TO PLACE.", "RED MEANS IT", "WILL NOT FIT.",
       "SLOT REFILLS."},
      {"FILL A ROW OR", "COLUMN TO", "CLEAR IT.", "NO FIT ENDS", "THE RUN."},
      {"CROSS TWO", "LINES FOR A", "BIGGER SCORE.", "CLEAR AGAIN",
       "IN 3 MOVES."},
      {"CLEAR LINES", "WITH STARS OR", "EARN POINTS.", "WIN STAGES TO",
       "REVEAL ART."}};
  panel(5, 6, 230, 148, 3);
  centered(15, heading[lesson], 5);
  panel(13, 30, 88, 88, 3);
  int row = lesson >= 2;
  int step = demo / 28;
  int blocked = lesson == 1 && step == 1;
  int left = blocked ? 1 : 3;
  for (int j = 0; j < 8; j++)
    for (int i = 0; i < 8; i++) {
      int x = 17 + i * 10, y = 34 + j * 10;
      int target = (j == 4 && row) || (lesson == 3 && i == 4);
      int ghost = (j == 4 && i >= left && i < left + 3);
      int filled = target || ((j == 6 || j == 7) && (i < 2 || i > 5)) ||
                   (i == 1 && j >= 3 && j <= 5);
      int c = 24 + 4 * ((i / 2 + j / 2) % 6);
      rect(x, y, 9, 9, 1);
      if (target && step == 3)
        continue;
      if (target && step == 2) {
        rect(x, y, 9, 9, 21);
        continue;
      }
      if (filled && !ghost) {
        rect(x, y, 9, 9, c - 1);
        rect(x, y, 8, 7, c);
        rect(x + 1, y + 1, 5, 1, c + 1);
      }
      if (ghost && lesson) {
        rect(x, y, 9, 9, blocked ? 7 : 4);
        rect(x + 1, y + 1, 7, 7, 1);
        rect(x + 2, y + 2, 5, 5, blocked ? 7 : 40);
      }
      if (target) {
        rect(x, y, 9, 1, 5);
        rect(x, y + 8, 9, 1, 5);
      }
      if (lesson == 4 && j == 4 && (i == 1 || i == 6)) {
        rect(x + 3, y + 1, 3, 7, 21);
        rect(x + 1, y + 3, 7, 3, 21);
      }
    }
  for (int i = 0; i < 3; i++) {
    int x = 14 + 30 * i;
    panel(x, 120, 26, 15, i == (lesson ? 1 : (step + 1) % 3) ? 5 : 2);
    const Shape *s = &shapes[i == 0 ? 7 : i == 1 ? 4 : 6];
    for (int j = 0; j < s->w * s->h; j++)
      if (s->cells[j] == '1')
        rect(x + 13 - s->w * 2 + j % s->w * 4, 128 - s->h * 2 + j / s->w * 4, 3,
             3,
             i == 0   ? 28
             : i == 1 ? 40
                      : 44);
  }
  for (int i = 0; i < 5; i++)
    label(110, 41 + 16 * i, tips[lesson][i], i < 2 ? 4 : 20);
  arrows(143);
  label(56, 140, "PAGE", 4);
  digits(102, 140, lesson + 1, 5);
  label(102, 140, "/5  B BACK", 4);
}
static void draw(void) {
  copy_screen(state == TITLE            ? title
              : state == CARD && !flash ? gallery + album * 38400
                                        : club,
              frame);
  if (state == TITLE) {
    panel(53, 96, 134, 43, 3);
    rect(58, 101 + titleChoice * 17, 124, 16, 2);
    centered(105, "START GAME", titleChoice ? 4 : 5);
    centered(122, "HOW TO PLAY", titleChoice ? 5 : 4);
    for (int j = -3; j <= 3; j++)
      rect(62, 108 + titleChoice * 17 + j, 4 - (j < 0 ? -j : j), 1, 5);
    int len = 0;
    while (version_label[len])
      len++;
    rect(116 - len * 4, 144, len * 8 + 8, 12, 0);
    centered(147, version_label, 20);
    for (int i = 0; i < 4; i++) {
      int x = 22 + i * 18, y = 31 + (i * 23) % 50, r = 1 + ((tick / 8 + i) % 4);
      rect(x - r, y, 2 * r + 1, 1, 21);
      rect(x, y - r, 1, 2 * r + 1, 21);
    }
  } else if (state == CARD && !flash) {
    int revealed = profile.completed - album * 6;
    if (revealed < 0)
      revealed = 0;
    if (revealed > 6)
      revealed = 6;
    static const int order[] = {1, 4, 0, 5, 2, 3};
    for (int i = revealed; i < 6; i++) {
      int j = order[i], x = j % 3 * 80, y = j / 3 * 68;
      rect(x, y, 80, 68, 0);
      rect(x + 1, y + 1, 78, 66, 1);
      label(x + 36, y + 30, "?", 3);
    }
    const char *names[] = {"MIRROR BALL", "SHADES", "DANCE FLOOR",
                           "DISCO FEVER"};
    rect(0, 136, 240, 24, 0);
    arrows(147);
    label(46, 144, names[album], 4);
    digits(167, 144, revealed, 5);
    label(167, 144, "/6", 5);
  } else if (state == EDIT) {
    panel(10, 6, 220, 148, 3);
    centered(15, "PLAYER NAME", 5);
    for (int i = 0; i < 10; i++)
      rect(61 + i * 12, 45, 10, 2, i == length ? 5 : 3);
    for (int i = 0; i < length; i++) {
      char c[] = {draft[i], 0};
      label(62 + i * 12, 34, c, 4);
    }
    for (int i = 0; i < 40; i++) {
      int x = 26 + i % 10 * 20, y = 59 + i / 10 * 15;
      if (cursor == i)
        rect(x - 5, y - 3, 17, 13, 5);
      char c[] = {keyboard[i], 0};
      label(x, y, c, cursor == i ? 0 : 4);
      if (i == 38)
        rect(x, y + 6, 7, 1, cursor == i ? 0 : 6);
    }
    centered(121, "A TYPE   B DELETE", 6);
    centered(136, length ? "START NEXT  SELECT EXIT" : "ENTER A NAME",
             length ? 4 : 5);
  } else if (state == COLOR) {
    panel(14, 15, 212, 130, 3);
    centered(28, "FAVORITE COLOR", 5);
    centered(48, draft, 24 + 4 * (paint - 1));
    for (int i = 1; i <= 6; i++) {
      int x = 26 + (i - 1) * 33;
      if (i == paint)
        panel(x - 5, 65, 25, 25, 5);
      tile(x, 70, i);
    }
    const char *colors[] = {"",       "TEAL", "PINK", "GOLD",
                            "PURPLE", "BLUE", "LIME"};
    centered(100, colors[paint], 24 + 4 * (paint - 1));
    centered(123, "A SAVE   B BACK", 4);
  } else if (state == PICK) {
    panel(3, 12, 234, 136, 3);
    centered(21, "CLASSIC RECORDS", 5);
    label(28, 39, "PLAYER", 20);
    label(134, 39, "RUN", 20);
    label(195, 39, "BEST", 20);
    for (int i = 0; i < 4; i++) {
      int y = 55 + i * 19;
      if (i == player)
        rect(8, y - 4, 224, 15, 2);
      if (!names[i][0]) {
        panel(10, y - 4, 15, 15, 3);
        label(28, y, "EMPTY", i == player ? 4 : 20);
        continue;
      }
      tile(10, y - 4, favorite[i]);
      label(28, y, names[i], i == player ? 5 : 4);
      digits(159, y,
             players[i].modes[0].active ? players[i].modes[0].run.score : 0, 6);
      digits(227, y, players[i].modes[0].best, 5);
    }
    centered(132, names[player][0] ? "A PLAY   SELECT EDIT" : "A CREATE PLAYER",
             4);
  } else if (state == MODE) {
    panel(16, 10, 208, 140, 3);
    centered(19, names[player], accent());
    const char *names[] = {"CLASSIC", "ADVENTURE", "PUZZLES"};
    for (int i = 0; i < 3; i++) {
      int y = 35 + 17 * i;
      if (i == mode && !guideChoice)
        rect(24, y - 4, 192, 15, 2);
      label(32, y, names[i], i == mode && !guideChoice ? 5 : 4);
      if (i == 0)
        digits(205, y, profile.modes[0].best, 6);
      if (i == 1) {
        label(133, y, "STAGE", 20);
        digits(205, y, profile.stage + 1, 6);
      }
      if (i == 2) {
        label(133, y, "NO", 20);
        digits(205, y, puzzle, 6);
      }
    }
    if (guideChoice)
      rect(24, 82, 192, 15, 2);
    label(32, 86, "HOW TO PLAY", guideChoice ? 5 : 4);
    if (guideChoice) {
      centered(112, "ILLUSTRATED GUIDE", 6);
      centered(133, "A OPEN", 4);
      return;
    }
    if (!mode) {
      centered(104, profile.patterned ? "PATTERN START" : "EMPTY START", 6);
      centered(118, "LEFT RIGHT TO SET", 20);
    } else {
      label(44, 104,
            objective(mode, level()) == 1   ? "CLEAR LINES"
            : objective(mode, level()) == 2 ? "EARN POINTS"
                                            : "CLEAR STARS",
            6);
      digits(195, 104, goal(mode, level()), 5);
    }
    if (mode == 1)
      centered(118, "SELECT GALLERY", 20);
    if (mode == 2)
      centered(118,
               profile.stamps[(puzzle - 1) / 8] & (1 << ((puzzle - 1) % 8))
                   ? "PUZZLE COMPLETE"
                   : "LEFT RIGHT TO PICK",
               20);
    centered(133,
             P.active && (mode != 2 || profile.puzzle == puzzle) ? "A RESUME"
                                                                 : "A START",
             4);
  } else if (state == HELP) {
    guide();
  } else {
    if (state == PLAY || flash)
      board();
    else if (state == CONFIRM) {
      panel(23, 40, 194, 80, 7);
      centered(52, "RESTART RUN", 5);
      centered(70, "LOSE CURRENT PROGRESS", 4);
      centered(96, "A RESTART   B CANCEL", 6);
    } else {
      panel(10, 10, 220, 140, 3);
      rect(15, 15, 210, 20, 2);
      label(21, 22,
            state == WON    ? "GOAL MET"
            : state == OVER ? "GAME OVER"
                            : "PAUSED",
            5);
      label(119, 22,
            mode == 0   ? "CLASSIC"
            : mode == 1 ? "ADVENTURE"
                        : "PUZZLES",
            4);
      label(202, 22, "P", 6);
      digits(218, 22, player + 1, 6);
      rect(102, 41, 1, 101, 2);
      for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++) {
          int h = G.board[j * 8 + i], x = 26 + i * 8, y = 42 + j * 8;
          rect(x, y, 7, 7, h == 7 ? 5 : h ? 24 + 4 * (h - 1) : 1);
          if (h)
            rect(x, y, 6, 1, 4);
        }
      label(20, 112, "SCORE", 6);
      digits(95, 124, G.score, 4);
      const char *opts[] = {state == WON && mode == 1 ? "NEXT STAGE"
                            : state == PAUSE          ? "RESUME"
                                                      : "PLAY AGAIN",
                            "EXIT", muted ? "SOUND OFF" : "SOUND ON",
                            "RESTART"};
      for (int i = 0; i < (state == PAUSE ? 4 : 3); i++) {
        int y = 48 + 23 * i;
        if (i == choice) {
          panel(105, y - 5, 123, 17, 5);
          for (int j = -4; j <= 4; j++)
            rect(110, y + 3 + j, 5 - (j < 0 ? -j : j), 1, 5);
        }
        label(120, y, opts[i], i == choice ? 5 : 4);
      }
      if (state != PAUSE) {
        label(114, 131, "BEST", 6);
        digits(216, 131, P.best, 4);
      }
    }
  }
}
enum {
  A = 1,
  B = 2,
  SELECT = 4,
  START = 8,
  RIGHT = 16,
  LEFT = 32,
  UP = 64,
  DOWN = 128,
  R = 256,
  L = 512
};
static void input(int k) {
  if (state == TITLE) {
    if (k & (UP | DOWN))
      titleChoice ^= 1;
    if ((k & SELECT) || ((k & (A | START)) && titleChoice)) {
      demo = lesson = 0;
      back = TITLE;
      state = HELP;
    } else if (k & (A | START)) {
      state = PICK;
      titleChoice = 0;
    }
    return;
  }
  int dy = !!(k & DOWN) - !!(k & UP), dx = !!(k & RIGHT) - !!(k & LEFT);
  if (state == EDIT) {
    cursor = (cursor / 10 + 4 + dy) % 4 * 10 + (cursor % 10 + 10 + dx) % 10;
    if (k & SELECT) {
      state = PICK;
      return;
    }
    if (k & B) {
      if (length)
        draft[--length] = 0;
      else
        state = PICK;
    }
    if (k & A && length < 10 && (cursor != 38 || length))
      draft[length++] = keyboard[cursor];
    if (k & START) {
      while (length && draft[length - 1] == ' ')
        length--;
      if (length) {
        draft[length] = 0;
        paint = favorite[player];
        state = COLOR;
      }
    }
    return;
  }
  if (state == COLOR) {
    paint = (paint + 5 + dx + dy) % 6 + 1;
    if (k & B) {
      state = EDIT;
      return;
    }
    if (k & SELECT) {
      state = PICK;
      return;
    }
    if (k & (A | START)) {
      int creating = !names[player][0];
      for (int i = 0; i < 10; i++)
        names[player][i] = i < length ? draft[i] : 0;
      favorite[player] = paint;
      name_save(1);
      state = creating ? MODE : PICK;
      mode = 0;
      puzzle = profile.puzzle ? profile.puzzle : 1;
    }
    return;
  }
  if (state == PICK) {
    if ((k & SELECT) || (!names[player][0] && (k & (A | START)))) {
      length = cursor = 0;
      while (length < 10 && names[player][length]) {
        draft[length] = names[player][length];
        length++;
      }
      state = EDIT;
      return;
    }
    player = (player + 4 + dy) % 4;
    if (k & B)
      state = TITLE;
    if (k & (A | START)) {
      state = MODE;
      mode = 0;
      puzzle = profile.puzzle ? profile.puzzle : 1;
    }
    return;
  }
  if (state == CARD) {
    album = (album + 4 + dx + !!(k & R) - !!(k & L)) % 4;
    if (k & (SELECT | B | A | START))
      state = back;
    return;
  }
  if (state == MODE) {
    if (dy) {
      int idx = ((guideChoice ? 3 : mode) + 4 + dy) % 4;
      guideChoice = idx == 3;
      if (!guideChoice)
        mode = idx;
    }
    if (k & B) {
      guideChoice = 0;
      state = PICK;
      return;
    }
    if (guideChoice) {
      if (k & (A | START)) {
        demo = lesson = 0;
        back = MODE;
        state = HELP;
      }
      return;
    }
    if (mode == 1 && k & SELECT) {
      album = profile.completed ? (profile.completed - 1) / 6 : 0;
      back = MODE;
      state = CARD;
      return;
    }

    if (!mode && dx) {
      profile.patterned = !profile.patterned;
      transfer(1);
    }
    if (mode == 2 && k & (L | R))
      puzzle = (puzzle + 365 + (k & R ? 10 : -10)) % 366 + 1;
    if (mode == 2 && dx)
      puzzle = (puzzle + 366 + dx - 1) % 366 + 1;
    if (k & (A | START)) {
      if (!P.active || (mode == 2 && puzzle != profile.puzzle))
        start();
      else {
        state = PLAY;
        flash = error = 0;
      }
    }
    return;
  }
  if (state == HELP) {
    if (dx || (k & (L | R)))
      demo = 0;
    lesson = (lesson + 5 + dx + !!(k & R) - !!(k & L)) % 5;
    if (k & (SELECT | B | A | START))
      state = back;
    return;
  }
  if (state == CONFIRM) {
    if (k & B)
      state = PAUSE;
    else if (k & A)
      start();
    return;
  }
  if (state != PLAY) {
    int count = state == PAUSE ? 4 : 3;
    choice = (choice + count + dy) % count;
    if (state == PAUSE && k & (START | B)) {
      state = PLAY;
      return;
    }
    if (k & A) {
      if (!choice) {
        if (state == PAUSE)
          state = PLAY;
        else
          start();
      } else if (choice == 1)
        state = PICK;
      else if (choice == 3)
        state = CONFIRM;
      else
        muted = !muted;
    }
    return;
  }
  if (k & START) {
    choice = 0;
    state = PAUSE;
    return;
  }
  if (k & SELECT) {
    demo = lesson = 0;
    back = PLAY;
    state = HELP;
    return;
  }
  move_cursor(&G, dx, dy);
  if (dx || dy || k & (B | L | R))
    error = 0;
  if (k & (B | L | R))
    cycle(&G, k & L ? -1 : 1);
  if (k & A) {
    int n = place(&G);
    if (n < 0) {
      error = 18;
      sound(1024, 0x7100);
      return;
    }
    error = 0;
    if (G.score > P.best)
      P.best = G.score;
    if (n)
      flash = 18;
    sound(n ? 1798 : 1665, 0x9200);
    if (!muted) {
      REG(0x78) = n ? 0x7300 : 0x4100;
      REG(0x7c) = n ? 0x8034 : 0x8052;
    }
    if (mode && remaining(&G, mode, level()) <= 0) {
      P.active = 0;
      state = WON;
      choice = 0;
      if (mode == 1) {
        profile.stage = (profile.stage + 1) % 24;
        if (profile.completed < 24)
          profile.completed++;
        album = profile.stage ? (profile.stage - 1) / 6 : 3;
        state = CARD;
        back = WON;
      } else
        profile.stamps[(puzzle - 1) / 8] |= 1 << ((puzzle - 1) % 8);
    } else if (!alive(&G)) {
      state = OVER;
      choice = 0;
      P.active = 0;
    }
    transfer(1);
  }
}
void play(void) {
  REG(0) = 128;
  REG(0x204) = 0x4317;
  REG(0x84) = 128;
  REG(0x80) = 0xbb77;
  REG(0x82) = 2;
  volatile uint16_t *pal = (volatile uint16_t *)0x05000000;
  for (unsigned i = 0; i < sizeof palette / 2; i++)
    pal[i] = palette[i];
  REG(0x102) = 0x83;
  titleChoice = guideChoice = lesson = album = 0;
  tick = flash = error = muted = mode = 0;
  state = TITLE;
  for (player = 0; player < 4; player++) {
    transfer(0);
    // Abandon incompatible prototype trays without losing names or records.
    for (int m = 0; m < 3; m++)
      for (int j = 0; j < 3; j++)
        if ((unsigned)profile.modes[m].run.hand[j] >=
            sizeof shapes / sizeof *shapes)
          profile.modes[m].active = 0;
    name_save(0);
  }
  player = 0;
  puzzle = 1;
  held = pending = 0;
  int old = 0, repeat = 0, page = 0;
  for (;;) {
    tick++;
    poll();
    int keys = held, k = pending;
    pending = 0;
    int dirty = k || tick == 1 || error == 1 || flash == 1 ||
                (flash && flash % 4 == 0) ||
                ((state == PLAY || state == TITLE) &&
                 tick % (state == TITLE ? 8 : 32) == 0);
    if (state == HELP) {
      demo = (demo + 1) % 112;
      if (demo % 28 == 0)
        dirty = 1;
    }
    if ((keys & 240) != (old & 240))
      repeat = 16;
    else if ((keys & 240) && !--repeat) {
      repeat = 5;
      k |= keys & 240;
      dirty = 1;
    }
    old = keys;
    if (error)
      error--;
    if (flash && state == PLAY && (k & START))
      flash = 0;
    if (flash) {
      flash--;
      if (flash == 0 && (state == WON || state == CARD))
        sound(1985, 0x9700);
      if (flash == 13 || flash == 8 || flash == 3)
        sound(flash == 13 ? 1849 : flash == 8 ? 1881 : 1943, 0x9300);
    } else if (k) {
      sound(k & 240 ? 1923 : 1849, k & 240 ? 0x3100 : 0x5100);
      input(k);
    }
    if (state == TITLE && tick < 100 && tick % 12 == 1) {
      static const int bell[] = {1547, 1714, 1798, 1849, 1881,
                                 1849, 1798, 1714, 1798};
      sound(bell[tick / 12], 0x8400);
      if (tick % 24 == 1) {
        REG(0x60) = 0;
        REG(0x62) = 0x6540;
        REG(0x64) = 0x8000 | (2 * bell[tick / 12] - 2048);
      }
    }
    if (dirty) {
      draw();
      page ^= 1;
      copy_screen(frame, (void *)(0x06000000 + page * 0xa000));
    }
    while (REG(6) >= 160) {
    }
    while (REG(6) < 160) {
    }
    REG(0) = 0x404 | page * 16;
  }
}
