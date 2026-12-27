// Pip seen from the back. The outside paws hold the rails. Opposite
// hands and feet trade places every nine pixels, the pitch of a rung.
// Keep these frames separate from the original side-view sprite bank.
const fur: Record<string, number> = {
  X: 0x140b0c, '#': 0x4f1507, o: 0xad4e1a, s: 0xae6c37, l: 0xf68f37, t: 0xf5b784,
  g: 0xffd469, r: 0xad3225, R: 0xe85032, w: 0xfff1cd,
};
const head = [
  '..##.......##..',
  '.#lo#.....#lo#.',
  '.#loo#####ooo#.',
  '.#oollllllloo#.',
  '..#lllooooool#.',
  '.#llolloooooo#.',
  '.#loolooooooos#',
  '.#ooooooooooos#',
  '#looooooooooss#',
  '#tloooooooooss#',
  '.#tssoooosoost#',
  '..#sssssoss##..',
  '....########...',
];
const tail = [
  '.....#######..',
  '...##llllllo#.',
  '..#llllloo#lo#',
  '.#llloooooo#o#',
  '#looooooooo#o#',
  '#loooooooo##o#',
  '#ooooooo#oo##.',
  '#oooososs###..',
  '#ooss#soloo#..',
  '.#ss#X#ooo#...',
  '..##X.#oool#..',
  '......Xoolll#.',
  '.......Xsoool#',
  '........#sooo#',
  '.........####.',
];
const coat = [
  '...######...',
  '..#oooool#..',
  '..#oolllol#.',
  '.#oolooooo#.',
  '.#looooooo#.',
  '#loooooooso#',
  '#ooooooosso#',
  '#sooossssos#',
  '.#ooooooss#.',
  '..###ss###..',
  '....####....',
];
const satchel = [
  '..#RRR#...',
  '.#rwggw#..',
  '##wwgww##.',
  '#RRwwwwR#.',
  '#Rrrrrrr#.',
  '.#rrggrr#.',
  '.#rrggrr#.',
  '..#######.',
];

export function climbingSheet() {
  const size = 40, frames = 18, width = size * frames;
  const pixels = Buffer.alloc(8 + width * size * 4);
  pixels.writeUInt32LE(width);
  pixels.writeUInt32LE(size, 4);
  for (let f = 0; f < frames; ++f) {
    // The origin is the centre of the ladder at Pip's feet.
    function stamp(left: number, top: number, rows: string[], side = 1) {
      for (const [j, row] of rows.entries()) for (let i = 0; i < row.length; ++i) {
        if (row[i] === '.') continue;
        const x = 20 + (left + i) * side, y = 31 + top + j;
        if (x < 0 || x >= size || y < 0 || y >= size || !(row[i] in fur)) throw new Error('Bad climbing frame');
        pixels.writeUInt32BE(fur[row[i]] * 256 + 255, 8 + (y*width + f*size + x)*4);
      }
    }
    const step = Math.abs(9 - f);
    const sway = step < 3 ? -1 : step > 6 ? 1 : 0;
    const lift = step > 2 && step < 7 ? 1 : 0;
    for (const side of [-1, 1]) {
      const foot = side < 0 ? -step : step - 9;
      for (let y = -8; y < foot; ++y) stamp(1, y, ['#soo#'], side);
      stamp(2, foot - 3, ['#oo#.', '#ool##', '#sott#', 'XXXXXX'], side);
      const hand = -27 - foot;
      for (let y = hand + 1; y <= -13; ++y)
        stamp(y > -16 ? 4 : y > -18 ? 5 : 6, y, ['#so#'], side);
    }
    stamp(-6 + sway, -15 + lift, coat);
    stamp(-7 + sway, -26 + lift, head);
    stamp(-5 + sway, -14 + lift, ['#######RRR#', '#RRRRRRR##.', '..##rr##...']);
    stamp(-18 + sway, -18 + (f < 9 ? 1 : 0), tail);
    stamp(-8 + sway, -8, ['.###...', '#ooo###', '.#slooo', '..####.']);
    stamp(-2 + sway, -13 + lift, satchel);
    for (const side of [-1, 1]) {
      const hand = -27 + (side < 0 ? step : 9 - step);
      stamp(6, hand - 1, ['.###.', '#tlt#', '#sos#', '.###.'], side);
    }
  }
  return { key: 'pip_ladder', pixels, frames, size };
}
