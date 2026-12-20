#include <pebble.h>
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

// The island's calendar follows local dates, including short Februaries.
static const char *const journal[] = {
    "Washed up",    "First flame", "Driftwood",    "Palm shelter", "Fresh water",   "Gone fishing",
    "Coconut haul", "Found seeds", "New shoots",   "Built a hut",  "Shell trail",   "Crab friend",
    "Log pile",     "Door frame",  "Palm roof",    "Rain barrel",  "Fruit trees",   "Night light",
    "Signal flag",  "First crops", "Fishing pier", "More planks",  "Raft started",  "Lashed logs",
    "Set the mast", "Sailcloth",   "Sea trials",   "Gather food",  "Last supplies", "Fair winds"};
static int days_in_month(int year, int month) {
  static const int8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return days[month] + (month == 1 && !(year % 4) && (year % 100 || !(year % 400)));
}
static Window *window;
static Layer *face;
static AppTimer *timer;
static struct tm now;
static BatteryChargeState battery;
static int day, days, frame, phase;
static bool covered;
enum { NIGHT, DAWN, DAY, DUSK };
#define W PBL_DISPLAY_WIDTH
#define H PBL_DISPLAY_HEIGHT
#define X(x) (((x) * W + 72) / 144)
#define Y(y) (((y) * H + 84) / 168)

// A virtual 144 x 168 pixel canvas. Scale edges instead of individual
// widths so adjacent tiles touch even on high resolution displays.
static GBitmapDataRowInfo rows[H];
#ifdef PBL_COLOR
#define COLOR(rgb, tone) (0xC0 | (((rgb) >> 18) & 48) | (((rgb) >> 12) & 12) | (((rgb) >> 6) & 3))
#else
#define COLOR(rgb, tone) (tone)
#endif
enum {
  ink = COLOR(0x000055, 0),
  white = COLOR(0xFFFFFF, 4),
  sky = COLOR(0x55AAFF, 2),
  navy = COLOR(0x0055AA, 0),
  blue = COLOR(0x0055FF, 0),
  sea = COLOR(0x00AAAA, 1),
  turquoise = COLOR(0x00FFFF, 3),
  mist = COLOR(0xAAFFFF, 4),
  violet = COLOR(0x5500AA, 0),
  lilac = COLOR(0xAA55AA, 1),
  rose = COLOR(0xFF5555, 2),
  peach = COLOR(0xFFAA55, 3),
  pink = COLOR(0xFFAAAA, 3),
  red = COLOR(0xFF0000, 1),
  orange = COLOR(0xFF5500, 2),
  sand = COLOR(0xFFFFAA, 4),
  gold = COLOR(0xFFAA00, 2),
  yellow = COLOR(0xFFFF00, 4),
  bark = COLOR(0x550000, 0),
  timber = COLOR(0xAA5500, 1),
  dark = COLOR(0x005555, 0),
  fern = COLOR(0x00AA00, 1),
  leaf = COLOR(0x55AA00, 2),
  lime = COLOR(0xAAFF55, 3)
};
static void box(int x, int y, int w, int h, int c) {
  int x1 = X(x), x2 = X(x + w), end = MIN(Y(y + h), H);
  for (int i = MAX(Y(y), 0); i < end; ++i) {
    const GBitmapDataRowInfo *row = rows + i;
    int a = MAX(x1, row->min_x), b = MIN(x2, row->max_x + 1);
    if (b <= a) continue;
#ifdef PBL_COLOR
    memset(row->data + a, c, b - a);
#else
    static const uint8_t patterns[][2] = {{0, 0}, {0x55, 0}, {0x55, 0xAA}, {0xFF, 0xAA}, {0xFF, 0xFF}};
    uint8_t bits = patterns[c][i & 1];
    while (a < b) {
      int count = MIN(8 - (a & 7), b - a);
      uint8_t mask = ((1 << count) - 1) << (a & 7);
      uint8_t *p = row->data + (a >> 3);
      *p = (*p & ~mask) | (bits & mask);
      a += count;
    }
#endif
  }
}
static void dot(int x, int y, int c) {
  box(x, y, 1, 1, c);
}
static void oval(int x, int y, int rx, int ry, int c) {
  int k = rx;
  for (int i = 0; i <= ry; i++) {
    while (k > 0 && (k * k - rx * rx) * ry * ry + i * i * rx * rx > rx * ry * ry)
      k--;
    box(x - k, y + i, 2 * k + 1, 1, c);
    if (i) box(x - k, y - i, 2 * k + 1, 1, c);
  }
}
static uint32_t seed;
static int roll(int n) {
  seed = seed * 1664525u + 1013904223u;
  return (seed >> 16) % n;
}
static int pulse(int f, int n) {
  int t = f % (2 * n);
  return t > n ? 2 * n - t : t;
}

static void cloud(int x, int y, int c, int shade) {
  box(x - 16, y, 33, 2, shade);
  box(x - 12, y - 2, 22, 3, c);
  box(x - 8, y - 5, 10, 3, c);
  box(x - 6, y - 7, 7, 2, c);
  box(x + 4, y - 4, 5, 3, c);
  box(x + 13, y - 1, 6, 1, c);
  box(x - 20, y + 3, 9, 1, shade);
}
static void sky_and_sea(int f) {
#ifdef PBL_COLOR
  static const uint8_t palette[][8] = {{ink, ink, violet, lilac, navy, ink, navy, dark},
                                       {violet, lilac, rose, peach, pink, navy, sea, turquoise},
                                       {navy, blue, sky, mist, white, blue, sea, turquoise},
                                       {violet, lilac, rose, orange, peach, violet, navy, sea}};
  const uint8_t *p = palette[phase];
#else
  // Silhouette the palms and camp against a paper-white horizon.
  static const uint8_t gray_sky[] = {0, 4, 4, 4, 4, 0, 0, 0};
  const uint8_t *p = gray_sky;
#endif
  bool night = phase == NIGHT;
  box(0, 0, 144, 88, p[0]);
  for (int i = 1; i < 5; i++) {
    int y = PBL_IF_ROUND_ELSE(46, 40) + 11 * i;
    if (y >= 88) continue;
    box(0, y, 144, 88 - y, p[i]);
    if (i > 1)
      for (int j = 0; j < 18; j++)
        box(roll(144), y - 1 - roll(3), 2 + roll(8), 1, p[i]);
  }
  for (int i = 0; i < 75; i++) {
    int x = roll(144), y = 2 + roll(58);
    if (y < 56 && ((y >= 19 && x > 15 && x < 129) || (y < 19 && x > 23 && x < 121))) continue;
    if (night && (i % 6 == 1)) {
      box(x - 1, y, 3, 1, mist);
      box(x, y - 1, 1, 3, mist);
    } else if (phase != DAY)
      dot(x, y, white);
  }
  int sy = night ? 67 : (phase == DAY ? 66 : 76);
  oval(18, sy, 11, 11, PBL_IF_COLOR_ELSE(night ? mist : yellow, ink));
  oval(18, sy, 9, 9, night ? white : sand);
  if (night) {
    oval(15, sy - 3, 2, 2, PBL_IF_COLOR_ELSE(mist, sky));
    oval(21, sy + 3, 3, 2, PBL_IF_COLOR_ELSE(mist, sky));
    box(12, sy + 2, 3, 2, mist);
  }
  int wind = (now.tm_min + f / 5) % 13;
  cloud(53 + wind, 67, PBL_IF_COLOR_ELSE(night ? navy : p[4], peach), p[2]);
  cloud(wind - 3, 76, night ? navy : p[4], p[2]);
  cloud(135 + wind, 77, night ? navy : p[4], p[2]);
  // A broken volcanic ridge on the horizon.
  for (int x = 0; x < 144; x++) {
    int h = MAX(MAX(16 - abs(x - 54) * 2 / 3, 11 - abs(x - 43) / 2),
                MAX(21 - abs(x - 137), 14 - abs(x - 127) / 2));
    if (h < 1) continue;
    h += roll(3);
    box(x, 88 - h, 1, h, PBL_IF_COLOR_ELSE(night ? navy : (phase == DAY ? sea : lilac), sky));
    int h2 = h / 2 + roll(3);
    box(x, 88 - h2, 1, h2, night ? ink : dark);
  }
  // Two gulls drift east while the plane is overhead.
  for (int i = 0; i < 2; i++) {
    int x = 42 + i * 10 + f / 5, y = 57 + i * 4 + pulse(f, 6) / 3;
    for (int j = -3; j <= 3; j++)
      dot(x + j, y - (abs(j) + 1) / 2, PBL_IF_COLOR_ELSE(night ? white : ink, ink));
  }
  box(0, 88, 144, 80, p[5]);
  box(0, 88, 144, 1, night ? sky : mist);
  box(0, 95, 144, 46, p[6]);
  box(0, 102, 144, 32, p[7]);
  box(0, 144, 144, 24, ink);
  for (int i = 0; i < 156; i++) {
    int x = roll(144), y = 89 + roll(55);
    box((x + f / 2) % 144, y, 2 + roll(8), 1, i % 3 == 0 ? mist : (y >= 136 ? p[6] : p[5]));
  }
  for (int y = 89; y < 114; y += 2)
    box(13 + roll(9), y, 2 + roll(9), 1, night ? mist : sand);
}
static void beach(int f) {
  int tide = pulse(f, 8) / 4;
  oval(72, 118, 66 + tide, 20 + tide, white);
  oval(69, 116, 63, 21, peach);
  oval(70, 115, 61, 19, sand);
  oval(82, 107, 48, 10, gold);
  oval(82, 106, 47, 9, leaf);
  oval(82, 105, 46, 8, fern);
  for (int i = 0; i < 32; i++) {
    int x = 32 + roll(85), y = 102 + roll(8);
    box(x, y, 2 + roll(2), 1, i % 3 == 0 ? lime : leaf);
  }
  for (int i = 0; i < 48; i++) {
    int x = 20 + roll(102), y = 116 + roll(16);
    if ((x - 70) * (x - 70) + 10 * (y - 115) * (y - 115) < 2870)
      box(x, y, 1 + roll(3), 1, i % 3 == 0 ? white : peach);
  }
  for (int i = 0; i < 22; i++) {
    int x = roll(144), y = 136 + roll(7);
    if (x < 39 || x > 101) box(x, y, 1 + roll(5), 1, mist);
  }
}
// Feathered fronds fan out along six different parabolas.
static void palm(int x, int y, int height, int dir, int sway) {
  int base = x - dir * height / 4;
  oval(base + 2, y, 10, 2, dark);
  for (int i = 0; i <= height; i++) {
    int a = base + dir * (i * i / (height * 4)), w = 6 - i * 3 / height;
    box(a - 2, y - i, w, 1, bark);
    if (i % 5 != 1) box(a - 1, y - i, w - 2, 1, timber);
    if (i % 5 >= 3) dot(a - 1, y - i, peach);
  }
  y -= height;
  for (int side = -1; side <= 1; side += 2) {
    for (int j = 0; j < 3; j++) {
      int length = height * (j == 1 ? 75 : 50) / 100;
      for (int i = length; i >= 0; i--) {
        int u = i * 24 / length;
        int a = x + side * i,
            b = y + (u * u / 24) - u * (39 - j * 14) / 24 + (side == 1 ? 2 : 0) + sway * i / length;
        int w = MAX(2, (29 - u) * height / 102);
        box(a, b - 1, 1, w + 3, dark);
        if ((i + j) % 5 != 0) {
          box(a, b - 1, 1, w + 1, PBL_IF_COLOR_ELSE(fern, ink));
          box(a, b - 2, 1, MAX(1, w / 2), PBL_IF_COLOR_ELSE(j == 2 ? leaf : lime, ink));
          if (i % 3 == 0) box(a, b + 1, 1, w, PBL_IF_COLOR_ELSE(leaf, sea));
        }
      }
    }
  }
  for (int i = 0; i < 3; i++) {
    int a = x - 4 + i * 4, b = y + 2 + (i & 1) * 3;
    oval(a, b, 2, 2, bark);
    box(a - 1, b - 1, 2, 2, timber);
  }
}
static void bush(int x, int y, int c) {
  oval(x, y, 7, 3, dark);
  for (int j = -2; j <= 2; j++) {
    int h = 7 - abs(j) * 2;
    box(x + j * 2 - 1, y - h, 3, h, c);
    dot(x + j * 2 - 1, y - h - 1, lime);
  }
}
static void hut(void) {
  oval(47, 113, 23, 3, peach);
  if (day >= 19) {
    box(44, 65, 2, 30, bark);
    box(46, 66, 12, 7, red);
    box(49, 68, 3, 3, sand);
    box(58, 68, 3, 6, red);
  }
  if (day >= 10) {
    box(30, 95, 33, 18, bark);
    for (int x = 31; x <= 61; x += 4) {
      box(x, 98, 3, 13, timber);
      box(x, 99, 1, 11, peach);
    }
    box(34, 101, 7, 6, bark);
    box(35, 102, 5, 4, day >= 18 ? yellow : ink);
    box(37, 102, 1, 4, bark);
    box(35, 104, 5, 1, bark);
    box(48, 98, 11, 15, day >= 14 ? gold : bark);
    box(49, 99, 9, 14, ink);
  } else {
    box(31, 99, 2, 14, bark);
    box(59, 99, 2, 14, bark);
  }
  int top = day >= 10 ? 78 : 89;
  for (int i = 0; i < 22; i++) {
    int x = 25 + i * 2, y = top + abs(i - 10) * 2;
    int roof = day >= 15 ? gold : leaf;
    box(x, y, 2, top + 25 - y, bark);
    box(x, y + 1, 2, top + 22 + roll(3) - y, day >= 15 ? timber : fern);
    box(x, y + 1, 2, top + 20 + roll(2) - y, roof);
    box(x, y + 1, 2, 2, day >= 15 ? sand : lime);
    if (i % 3 == 1) box(x, top + 17, 1, 4, day >= 15 ? timber : fern);
    if (i > 2 && i < 19) box(x, top + 15 + (i % 2), 2, 1, day >= 15 ? peach : fern);
    if (i > 5 && i < 16) box(x, top + 9 + (i % 2), 2, 1, day >= 15 ? peach : fern);
  }
}
static void crate(int x, int y) {
  box(x - 5, y - 8, 11, 9, bark);
  box(x - 4, y - 7, 9, 7, timber);
  box(x - 4, y - 7, 9, 1, gold);
  for (int i = -3; i <= 3; i++)
    dot(x + i, y - 4 + i, peach);
  box(x - 1, y - 8, 2, 3, sand);
}
static void raft(int f) {
  int x = day == days ? 16 : 19, y = day == days ? 113 + pulse(f, 6) / 3 : 116;
  for (int i = 0; i < (day >= 24 ? 4 : 2); i++) {
    box(x - 11, y + i * 2, day == days ? 36 : 23, 2, bark);
    box(x - 10, y + i * 2, day == days ? 33 : 20, 1, peach);
  }
  if (day >= 25) box(x - 1, y - 20, 2, 22, bark);
  if (day >= 26)
    for (int i = 0; i < 18; i++) {
      box(x + 1, y - 19 + i, 2 + i / 2, 1, i >= 9 && i < 12 ? red : white);
      box(x - 2 - i / 3, y - 18 + i, 1 + i / 3, 1, sand);
    }
  if (day >= 27) box(x + 1, y - 20, 6, 3, red);
}
static void camp(int f) {
  palm(40, 107, 28, -1, 0);
  bush(25, 109, leaf);
  bush(77, 108, leaf);
  palm(108, 107, 35, 1, pulse(f, 8) / 4 - 1);
  bush(116, 108, fern);
  bush(125, 112, leaf);
  if (day >= 4) hut();
  if (day >= 5) {
    box(106, 105, 10, 10, day >= 16 ? timber : bark);
    box(105, 104, 12, 4, bark);
    box(106, 105, 10, 2, turquoise);
    if (day >= 16) {
      box(106, 109, 10, 1, ink);
      box(106, 113, 10, 1, ink);
    }
  }
  if (day >= 7) {
    oval(117, 116, 3, 3, bark);
    oval(122, 117, 2, 2, timber);
    box(115, 114, 3, 1, white);
  }
  if (day >= 8) {
    oval(38, 121, 10, 2, timber);
    for (int i = 0; i < 3; i++) {
      int x = 32 + i * 6;
      dot(x, 120, white);
      if (day >= 9) {
        box(x, 117, 1, 4, dark);
        box(x - 2, 117, 2, 2, fern);
        box(x + 1, 116, 2, 2, leaf);
      }
      if (day >= 20) oval(x, 117, 2, 2, red);
    }
  }
  if (day >= 11)
    for (int i = 0; i < 7; i++)
      box(51 + i * 2, 116 + i * 2, 3, 1, timber);
  if (day >= 17)
    for (int i = 0; i < 4; i++)
      oval(111 + i * 4, 105 + i % 2 * 2, 1, 1, orange);
  if (day >= 21) {
    for (int i = 0; i < (day >= 22 ? 10 : 7); i++) {
      int x = 33 - i * 4;
      if ((i & 3) == 0) box(x, 108, 2, 11, bark);
      box(x, 108, 4, 5, bark);
      box(x, 108, 3, 3, peach);
    }
  }
  if (day >= 23) raft(f);
  if (day >= 28 && day < days) crate(16, 118);
  if (day >= 29 && day < days) crate(118, 124);
}
static void fire(int f) {
  int x = 98, y = 121;
  oval(x, y, 12, 3, peach);
  for (int i = -7; i <= 7; i++) {
    box(x + i, y - 1 + i / 3, 1, 3, bark);
    box(x + i, y - 1 - i / 3, 1, 3, bark);
  }
  if (day >= 2) {
    for (int i = -5; i <= 5; i++) {
      int h = 11 - abs(i) + pulse(f + i + 6, 3);
      h -= (i == 2 || i == -2) ? 4 : 0;
      box(x + i, y - h, 1, h, red);
      if (abs(i) < 5) box(x + i, y - h + 2, 1, h - 2, orange);
      if (abs(i) < 3) box(x + i, y - h + 5, 1, h - 5, yellow);
    }
    for (int i = 0; i < 4; i++)
      dot(x - 3 + (i * 5 + f / 4) % 7, y - 14 - (f + 4 * i) % 12, orange);
  }
  if (day >= 3) {
    for (int i = 0; i < (day >= 13 ? 5 : 2); i++) {
      int a = 103 + i % 3 * 4, b = 124 - i / 3 * 4;
      box(a, b - 5, 4, 5, bark);
      box(a + 1, b - 4, 2, 3, peach);
    }
  }
}
static void castaway(int x, int y, int f) {
  int a = pulse(f + 1, 6) / 5;
  oval(x, y, 9, 2, peach);
  // Boots, cutoffs, shirt and arms.
  for (int i = -1; i <= 1; i += 2) {
    box(x + i * 3 - 1, y - 7, 3, 6, timber);
    box(x + i * 4 - 2, y - 2, 5, 2, bark);
  }
  y -= a;
  box(x - 5, y - 10, 11, 6, ink);
  box(x - 4, y - 9, 9, 4, navy);
  box(x - 6, y - 16, 13, 9, ink);
  box(x - 5, y - 15, 11, 7, white);
  box(x - 5, y - 10, 11, 2, mist);
  box(x - 8, y - 14, 3, 7, bark);
  box(x - 8, y - 14, 2, 6, peach);
  if (frame > 0) {
    int dx = pulse(f, 4) / 2;
    box(x + 6, y - 16, 4, 4, bark);
    box(x + 7 + dx, y - 21, 3, 8, bark);
    box(x + 6, y - 15, 3, 2, peach);
    box(x + 8 + dx, y - 21, 2, 7, peach);
  } else {
    box(x + 6, y - 14, 3, 7, bark);
    box(x + 6, y - 14, 2, 6, peach);
    if (day >= 6 && day < days) {
      for (int j = 0; j < 16; j++)
        dot(x + 8 + j / 3, y - 8 - j, bark);
      box(x + 13, y - 24, 2, 3, ink);
    }
  }
  // Sunburned cheeks, salt-crusted beard and a red bandanna.
  box(x - 7, y - 25, 15, 9, bark);
  box(x - 5, y - 27, 11, 13, bark);
  box(x - 2, y - 14, 7, 1, bark);
  box(x - 4, y - 23, 11, 6, peach);
  box(x - 6, y - 21, 2, 3, peach);
  box(x - 1, y - 21, 2, 3, ink);
  box(x + 5, y - 21, 2, 3, ink);
  box(x + 1, y - 16, 4, 1, white);
  box(x - 7, y - 26, 15, 3, red);
  box(x - 5, y - 28, 10, 2, red);
  box(x - 5, y - 26, 7, 1, pink);
  box(x - 10, y - 25, 4, 3, red);
  box(x - 12, y - 23, 4, 2, red);
}
static void crab(int f) {
  int x = 36 + pulse(f, 8), y = 130;
  for (int i = -1; i <= 1; i += 2) {
    box(x + i * 3 - 1, y + 1, 3, 2, bark);
    box(x + i * 5 - 1, y - 2, 3, 3, red);
    box(x + i * 2, y - 3, 1, 3, ink);
  }
  box(x - 4, y - 1, 9, 3, red);
  box(x - 2, y - 1, 5, 1, orange);
}
// A wrist flick calls a supply flight. The plane passes just over the
// palm canopy and releases its cargo over the west beach.
static void airlift(int f) {
  int x = 160 - 4 * f, y = 64;
  if (x > -18) {
    box(x - 11, y - 2, 22, 5, ink);
    box(x - 9, y - 3, 17, 6, white);
    box(x - 7, y - 3, 4, 3, ink);
    box(x - 2, y - 3, 2, 2, blue);
    box(x + 7, y - 7, 4, 6, red);
    box(x - 12, y - 1, 22, 2, red);
    box(x - 3, y, 6, 3, white);
    box(x - 2, y + 3, 8, 4, ink);
    box(x - 2, y + 3, 8, 3, white);
    box(x + 1, y + 6, 5, 2, red);
    box(x - 13, y - 4, 1, 8, (f & 1) ? white : ink);
    box(x + 13, y, 12, 1, mist);
  }
  int release = (day == days ? 25 : 35);
  if (f >= release) {
    int drop = MIN(122, 64 + (f - release) * 2);
    int a = (day == days ? 58 : 20) + pulse(f, 6) / 2;
    if (drop < 122) {
      for (int i = 0; i < 10; i++) {
        dot(a - 8 + i / 2, drop - 17 + i, ink);
        dot(a + 8 - i / 2, drop - 17 + i, ink);
      }
      for (int i = -9; i <= 9; i++) {
        int h = 7 - i * i / 13;
        box(a + i, drop - 17 - h, 1, h + 1, abs(i) > 3 ? red : white);
      }
    }
    crate(a, drop);
  }
}
static const uint8_t digits[10][7] = {{14, 27, 27, 27, 27, 27, 14}, {4, 12, 28, 12, 12, 12, 30},
                                      {30, 3, 3, 14, 24, 24, 31},   {30, 3, 3, 14, 3, 3, 30},
                                      {6, 14, 22, 22, 31, 6, 6},    {31, 24, 24, 30, 3, 3, 30},
                                      {14, 24, 24, 30, 27, 27, 14}, {31, 3, 6, 6, 12, 12, 12},
                                      {14, 27, 27, 14, 27, 27, 14}, {14, 27, 27, 15, 3, 3, 14}};
static void clock_art(void) {
  int h = (now.tm_hour + 11) % 12 + 1;
  bool short_hours = h < 10;
  int nums[] = {h / 10, h % 10, -1, now.tm_min / 10, now.tm_min % 10};
  int y = PBL_IF_ROUND_ELSE(27, 21);
  for (int shadow = 1; shadow >= 0; shadow--) {
    int x = (short_hours ? 34 : 22) - PBL_IF_ROUND_ELSE(6, 2);
    for (int d = short_hours; d < 5; d++) {
      if (d == 2) {
        for (int j = 0; j < 2; j++)
          box(x + shadow, y + 6 + j * 12 + 2 * shadow, 5, 5, shadow ? ink : yellow);
        x += 9;
      } else {
        for (int i = 0; i < 7; i++)
          for (int j = 0; j < 5; j++)
            if (digits[nums[d]][i] & (16 >> j))
              box(x + j * 4 + shadow, y + i * 4 + 2 * shadow, 4, 4,
                  shadow ? ink : (i == 6 ? mist : white));
        x += 24;
      }
    }
  }
  int bx = PBL_IF_ROUND_ELSE(95, 100), by = PBL_IF_ROUND_ELSE(16, 8);
  box(bx, by, 16, 8, white);
  box(bx + 16, by + 2, 2, 4, white);
  box(bx + 1, by + 1, 14, 6, ink);
  int pct = battery.charge_percent;
  box(bx + 2, by + 2, (pct * 12 + 50) / 100, 4, battery.is_charging ? lime : (pct <= 20 ? red : mist));
}
static void label(GContext *ctx, const char *s, int cx, int y, GColor color) {
#if PBL_DISPLAY_WIDTH >= 200
  const char *fontkey = FONT_KEY_GOTHIC_18_BOLD;
#else
  const char *fontkey = FONT_KEY_GOTHIC_14_BOLD;
#endif
  graphics_context_set_text_color(ctx, color);
  graphics_draw_text(ctx, s, fonts_get_system_font(fontkey), GRect(X(cx) - W / 2, Y(y), W, 32),
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentCenter, NULL);
}
static void render(Layer *layer, GContext *ctx) {
  GBitmap *fb = graphics_capture_frame_buffer(ctx);
  if (!fb) return;
  for (int y = 0; y < H; y++)
    rows[y] = gbitmap_get_data_row_info(fb, y);
  seed = now.tm_mon + now.tm_year * 12;
  int f = frame ? frame : now.tm_min;
  sky_and_sea(f);
  beach(f);
  camp(f);
  fire(f);
  if (day == days)
    castaway(33, 114 + pulse(f, 6) / 3, f);
  else
    castaway(74, 125, f);
  if (day >= 12) crab(f);
  if (frame) airlift(frame);
  clock_art();
  int py = PBL_IF_ROUND_ELSE(158, 162);
  int left = PBL_IF_ROUND_ELSE(49, 12);
  box(left, py, 144 - left * 2, 2, PBL_IF_COLOR_ELSE(navy, sea));
  box(left, py, (144 - left * 2) * day / days, 2, PBL_IF_COLOR_ELSE(peach, white));
  graphics_release_frame_buffer(ctx, fb);
  char date[24], msg[40];
  strftime(date, sizeof(date), "%a %d %b", &now);
  for (char *c = date; *c; c++)
    if (*c >= 'a' && *c <= 'z') *c -= 32;
  label(ctx, now.tm_hour < 12 ? "AM" : "PM", ((now.tm_hour + 11) % 12 < 9 ? 122 : 133) - PBL_IF_ROUND_ELSE(6, 2),
        PBL_IF_ROUND_ELSE(41, 32), GColorWhite);
  label(ctx, date, 60, PBL_IF_ROUND_ELSE(11, 2), GColorWhite);
  const char *entry = frame ? (frame >= 64 ? "Supplies!" : "Air drop")
                            : (day == days ? "Sail away!" : journal[day - 1]);
  snprintf(msg, sizeof(msg), PBL_IF_ROUND_ELSE("%02d / %s", "Day %d / %s"), day, entry);
  label(ctx, msg, 72, PBL_IF_ROUND_ELSE(141, 144), GColorWhite);
}
static void tick(struct tm *t, TimeUnits units) {
  now = *t;
  days = days_in_month(now.tm_year + 1900, now.tm_mon);
  day = now.tm_mday;
#ifdef DEBUG_DAY
  day = DEBUG_DAY;
  if (day > days) day = days;
  if (day < 1) day = 1;
  now.tm_wday = (now.tm_wday + day - now.tm_mday + 35) % 7;
  now.tm_mday = day;
#endif
#ifdef DEBUG_HOUR
  now.tm_hour = DEBUG_HOUR;
#endif
  int h = now.tm_hour;
  phase = (h < 6 || h >= 20) ? NIGHT : h < 8 ? DAWN : h < 17 ? DAY : DUSK;
  layer_mark_dirty(face);
}
static void charge(BatteryChargeState state) {
  battery = state;
  layer_mark_dirty(face);
}
static void animate(void *data) {
  timer = NULL;
  if (++frame >= 80) frame = 0;
  if (frame) {
    timer = app_timer_register(150, animate, NULL);
    if (!timer) frame = 0;
  }
  layer_mark_dirty(face);
}
static void tap(AccelAxisType axis, int32_t direction) {
  if (!frame && !covered && !quiet_time_is_active()) {
    APP_LOG(APP_LOG_LEVEL_INFO, "Air drop!");
    animate(NULL);
  }
}
static void focus(bool active) {
  covered = !active;
  if (!active && timer) {
    app_timer_cancel(timer);
    timer = NULL;
    frame = 0;
  }
  if (active) layer_mark_dirty(face);
}
int main(void) {
  window = window_create();
  face = window_get_root_layer(window);
  layer_set_update_proc(face, render);
  time_t stamp = time(NULL);
  tick(localtime(&stamp), MINUTE_UNIT);
  charge(battery_state_service_peek());
  window_stack_push(window, false);
  tick_timer_service_subscribe(MINUTE_UNIT, tick);
  battery_state_service_subscribe(charge);
  accel_tap_service_subscribe(tap);
  app_focus_service_subscribe(focus);
  APP_LOG(APP_LOG_LEVEL_INFO, "Island day %d, free heap %d", day, (int)heap_bytes_free());
  app_event_loop();
  if (timer) app_timer_cancel(timer);
  app_focus_service_unsubscribe();
  accel_tap_service_unsubscribe();
  battery_state_service_unsubscribe();
  tick_timer_service_unsubscribe();
  window_destroy(window);
}
