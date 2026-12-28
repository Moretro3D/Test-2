#pragma once
// Icones 22x22 des quatre jauges : faim, joie, energie, hygiene.
static const char *const GAUGE_ICONS[4][22] = {
  {
    "......................",
    "......................",
    "............b..lll....",
    "............b.llll....",
    "...........b.lll......",
    "...........b..l.......",
    "......oooo.boooo......",
    "....oohhhhooccccoo....",
    "...ohhhhcccccccccco...",
    "..ohhhwcccccccccccco..",
    "..ohhwccccccccccccco..",
    "..ohhwccccccccccccco..",
    ".ohcccccccccccccccsso.",
    ".occccccccccccccsssso.",
    "..occccccccccccsssso..",
    "..occcccccccccssssso..",
    "..occccccccccsssssso..",
    "...occcccccssssssso...",
    "....ooccccoossssoo....",
    "......oooo..oooo......",
    "......................",
    "......................",
  },
  {
    "......................",
    "......................",
    "......o........o......",
    "....oohooo..ooocoo....",
    "...ohhhhhhoohccccco...",
    "..ohhhwhhhhhccccccco..",
    "..ohhwhhhhhcccccccco..",
    ".ohhhwhhhhcccccccccco.",
    "..ohhhhhccccccccccco..",
    "..ohhhhcccccccccccco..",
    "..ohhhccccccccccccco..",
    "...ohccccccccccccco...",
    "....occcccccccccco....",
    ".....occcccccccco.....",
    "......occcccccco......",
    ".......occcccco.......",
    "........occcco........",
    ".........ocso.........",
    "..........oso.........",
    "..........oo..........",
    "......................",
    "......................",
  },
  {
    "......................",
    ".............oo.......",
    "............oho.......",
    "...........oho........",
    "..........ohho........",
    ".........ohho.........",
    ".........ohco.........",
    "........ohcco.........",
    ".......occcccoooo.....",
    "......occccccccco.....",
    ".....occcccccccco.....",
    "....occcccccccco......",
    "....oooooccccco.......",
    ".........occco........",
    ".........occo.........",
    ".........oco..........",
    "........oco...........",
    "........oo............",
    "........oo............",
    "........o.............",
    "......................",
    "......................",
  },
  {
    "......................",
    "......................",
    "..........oo..........",
    "..........oho.........",
    ".........ohho.........",
    "........ohhhco........",
    "........ohhcco........",
    ".......ohhcccco.......",
    ".......occcccco.......",
    "......occcccccco......",
    ".....occcccccccco.....",
    ".....occcccccccco.....",
    ".....occcccccccco.....",
    "....occcwcccccccso....",
    "....occcwccccccsso....",
    ".....occwcccccsso.....",
    ".....occcwcccssso.....",
    ".....occcccssssso.....",
    "......occcssssso......",
    ".......ooossooo.......",
    "..........oo..........",
    "......................",
  },
};
static uint16_t gaugeIconColor(uint8_t icon, char k) {
  static const uint16_t C[4][4] = {
    { C565(0xe2,0x34,0x34), C565(0xff,0x78,0x68), C565(0xa8,0x18,0x30), C565(0x5c,0x10,0x24) },
    { C565(0xf0,0x48,0x78), C565(0xff,0x96,0xb4), C565(0xb8,0x20,0x58), C565(0x64,0x10,0x38) },
    { C565(0xff,0xce,0x30), C565(0xff,0xf0,0x96), C565(0xec,0x96,0x18), C565(0x80,0x48,0x08) },
    { C565(0x48,0xac,0xf0), C565(0xaa,0xe0,0xff), C565(0x24,0x70,0xc8), C565(0x10,0x38,0x78) },
  };
  switch (k) {
    case 'c': return C[icon][0]; case 'h': return C[icon][1]; case 's': return C[icon][2]; case 'o': return C[icon][3];
    case 'b': return C565(0x70,0x44,0x20); case 'l': return C565(0x54,0xb0,0x48);
  }
  return UI_WHITE;
}
void drawGaugeIcon(uint8_t icon, int x, int y, int s) {   // coin haut gauche
  for (int r = 0; r < 22; r++) for (int c = 0; c < 22; c++) {
    const char k = GAUGE_ICONS[icon][r][c];
    if (k != '.') gfx->fillRect(x + c * s, y + r * s, s, s, gaugeIconColor(icon, k));
  }
}
