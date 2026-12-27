// Postal customers face the approaching courier. Three poses per character
// fit in a single sheet narrower than 2048 pixels on the handheld.
const cast = [
  // Recipient, silhouette, fur, shadow, coat, accessory, greeting.
  ['Fern', 'hare', 0xe99252, 0xa54139, 0x26bc8d, 'leaf', 'Made it!'],
  ['Iona', 'mouse', 0xaac2d1, 0x6c739a, 0xe56f28, 'goggles', 'All fixed!'],
  ['Finch', 'bird', 0xffcb40, 0xe77632, 0x4197cc, 'blue cap', 'Ahoy!'],
  ['The canopy', 'acorn', 0xd68437, 0x943941, 0x79c04b, 'oak', 'We are safe!'],
  ['Queen Bea', 'bee', 0xffcf42, 0xd47221, 0xbf406e, 'crown', 'Honey time!'],
  ['Wick', 'bug', 0x85cfa9, 0x38838b, 0xec7f25, 'light', 'Light it up!'],
  ['Skipper', 'raccoon', 0x899cb8, 0x505784, 0x328cb5, 'sailor', 'All aboard!'],
  ['Poppy', 'hare', 0xffeed5, 0xe28f83, 0xdb4873, 'bow', 'Pie for two!'],
  ['Chime', 'fawn', 0x97d5ef, 0x6273a3, 0xae487a, 'bell', 'Ding dong!'],
  ['Bud', 'frog', 0x96d445, 0x3f9650, 0x5998d9, 'flower', 'It sprouted!'],
  ['Mimi', 'cat', 0x855697, 0x483864, 0xe24681, 'top hat', 'Ta da!'],
  ['Tock', 'clock', 0xf9b242, 0xa04a28, 0x62a7b7, 'key', 'On time!'],
  ['Nova', 'owl', 0x9075c8, 0x503876, 0x506ed8, 'star', 'A meteor!'],
  ['Quill', 'bird', 0xf2e1d2, 0xc18f83, 0x544caa, 'plume', 'Signed!'],
  ['Maestro', 'frog', 0x42d5b0, 0x2b816d, 0x4b5594, 'tie', 'Bravo!'],
  ['Ember', 'drake', 0xf37941, 0x93363a, 0xfdc247, 'flame', 'Toasty!'],
  ['Bramble', 'bear', 0xb75d38, 0x66333d, 0x82ab59, 'nightcap', 'Yaaawn...'],
  ['The Baron', 'drake', 0xba3347, 0x662948, 0x624584, 'crown', 'A rematch!'],
  ['The forest', 'acorn', 0xf8bd49, 0xbd5d31, 0x31b589, 'bloom', 'Welcome home!'],
] as const;

export function resident(name: string) {
  const i = cast.findIndex(([who]) => who === name);
  if (i < 0) throw new Error('No Tekko recipient for ' + name);
  return { first: i * 3, greeting: cast[i][6] };
}

export function residentSheet() {
  const size = 32, frames = cast.length * 3, width = size * frames;
  const pixels = Buffer.alloc(8 + width * size * 4);
  pixels.writeUInt32LE(width);
  pixels.writeUInt32LE(size, 4);
  for (const [index, [, shape, fur, shadow, coat, item]] of cast.entries()) {
    const ink: Record<string, number> = {
      K: 0x251b37, D: 0x55304a, b: shadow, f: fur, c: coat, C: 0xffe4ac, U: 0xf6f0dd,
      W: 0xfffffc, B: 0x3b64ab, S: 0x78dfed, P: 0xfa967a, V: 0xbe305d, R: 0xff4b62,
      G: 0x298265, L: 0xb0df44, Y: 0xffd436, O: 0xe48229, T: 0x926147,
    };
    for (let pose = 0; pose < 3; ++pose) {
      const happy = pose === 2, blink = pose === 1;
      const frame = index * 3 + pose;
      function stamp(x: number, y: number, ...rows: string[]) {
        rows.forEach((row, j) => {
          for (let i = 0; i < row.length; ++i) {
            const dot = row[i];
            if (dot === '.') continue;
            const u = x+i, v = y+j;
            if (u<0 || v<0 || u>=size || v>=size || !(dot in ink)) throw new Error('Invalid recipient pixel');
            pixels.writeUInt32BE(ink[dot]*256+255, 8+(v*width + frame*size + u)*4);
          }
        });
      }
      const up = happy ? -1 : 0;
      const head = (x: number, y: number, ...rows: string[]) => stamp(x, y+up, ...rows);
      // Tails, folded wings and feet are behind the jacket.
      if (shape === 'raccoon' || shape === 'cat' || shape === 'drake') {
        stamp(20, 18, '.......KKK', '......KffbK', '.....KffbbK', '....KbbbbK', '...KfffbK',
          '..KfffbK', '.KbbbbK', 'KffbbK', 'KKKKK');
      }
      if (shape === 'bee' || shape === 'bug')
        stamp(20, blink ? 16 : 14, '...KKKKK','..KUWWSSK','.KUSSWSK','KUSSWSK','KSSSSK','KSSSK','KKKK');
      stamp(9, 25, '.KKKKK..KKKKK','KbbbbKKKbbbbbK','KffffK.KffffbK','KKKKK..KKKKKK');
      stamp(8, 16+up, '..KKKKKKKKKKK','.KbbbbbbbbbbbK','KcccccUUcccccbK','KccccCUUcccccbbK',
        'KcccccUUcccbbbK','KbbcYcUUcYcbbbK','.KbbbcUUcbbbbK','.KccccUUcccccK','..KbbbbbbbbbK','...KKKKKKKKK');
      if (shape === 'bee') stamp(10, 21+up, 'DYYYYYYYYYYD','DDDDDDDDDDDD','DYYYYYYYYYYD','DDDDDDDDDDDD');
      if (happy) stamp(1, 13, '.KKK.', 'KfffbK', 'KfCfK', '.KffbK', '..KccK', '...KccK', '....KcccK', '.....KcccK');
      else stamp(6, 19, '.KKK','KccbK','KffbK','KfbK','.KK');
      stamp(19, 19+up, '.KKK','KccbK','KffbK','KfbK','.KK');

      for (const x of [8,19]) {
        if (shape === 'hare') head(x, 1, '.KKK','KfffK','KfPbK','KfPbK','KfPbK','KfPbK','KfPbK','KffbK','KffbK','KbbbK');
        if (shape === 'mouse' || shape === 'bear') head(x-1, 5, '.KKKKK','KffffbK','KfPPfbK','KfPPfbK','KffbbbK','.KbbbK');
        if (shape === 'cat' || shape === 'owl' || shape === 'raccoon')
          head(x, 5, '..K','..KK','.KfbK','.KffbK','KfPPbK','KfffbbK');
        if (shape === 'fawn') head(x-1, 2, 'K.K','K.K.K','KOKOK','.KOK','..OK','..KK','.KffbK','KfPPfbK','.KffbK');
        if (shape === 'drake') head(x, 4, '..KK','..KCK','.KCCK','.KYYK','KOOOK','KbbfbK');
        if (shape === 'bee' || shape === 'bug') head(x, 4, '.KKK','KYYK','.KKK','..K','..K','..K');
      }
      if (shape === 'owl') head(19, 12, '...KK', '...KbK', '...KbfK', '...KffbK', '...KbbK', '...KK');
      if (shape === 'clock') head(7, 8, 'KKKKKKKKKKKKKKKKK','KbbbbbbbbbbbbbbbK','KfCCCCCCCCCCCCCfK');
      else head(7, 7, '.....KKKKKKK','...KKfffffffKK','..KffCCffffffbK','.KfffCfffffffbbK');
      head(6, 11, '.KffffffffffffffbK','KffffffffffffffffbK','KffffffffffffffffbK',
        'KffffffffffffffffbK','KffffffffffffffffbK','KffffffffffffffffbK',
        '.KffCCCCCCCCfffbbK','..KbbCCCCCCCCbbbK','...KKbbbbbbbbbKK','.....KKKKKKKKK');
      const mask = shape === 'raccoon' ? 'K' : shape === 'clock' ? 'S' : 'U';
      const frog = shape === 'frog', eyes = frog ? 9 : 12;
      for (const x of [10,17]) {
        if (frog) head(x-2, 7, '.KKKK','KffffK','KUUUbK','KUUUbK','KUUUbK');
        if (shape === 'owl' || shape === 'raccoon' || shape === 'clock') {
          head(x-2,11, '.'+mask.repeat(4),...Array(4).fill(mask.repeat(6)),'.'+mask.repeat(4));
        }
        if (shape === 'raccoon') head(x-1, 12, 'UUUU','UUUU','UUUU','UUUU');
        if (blink) head(x-1,eyes+2,'KKKK');
        else if (happy) head(x-1,eyes+1,'.KK.','K..K');
        else head(x,eyes,'KK','WK','KK','KK');
        head(x-2,16,'PP');
      }
      if (shape === 'bird' || shape === 'owl') head(11,15,'..KKK','.KYYOK','KOOOK','.KKK');
      else if (happy) head(12,15,'.KKKK','KRRRK','.KPK','..K');
      else head(12,15,'.KKK','..K','.K.K');
      if (item === 'leaf' || item === 'oak' || item === 'bloom') {
        if (shape === 'acorn') head(5,6,'.....KKKKKKKKK','...KKTTTCTTTTTKK','..KTTTCTTTTTTTTTK',
          '.KTTDTTTDTTTDTTTDK','KDDDDDDDDDDDDDDDDDK','.KKKKKKKKKKKKKKKKK');
        head(13, 2, '......KKKK','....KKLLGK','...KLLGGK','..KLGGGK','.KGGKKK','KGGK');
      }
      if (item === 'flower' || item === 'bloom' || item === 'bow')
        head(16,5,'.KK..KK','KRRKKVVK','KRPYYRVK','KRVYYVVK','.KK..KK');
      if (item === 'goggles') head(6,7,'..KKKK..KKKK','KKOSSSKOSSSOKKKK','KTOUSSKOUSSOOTTK',
        'KKKOOKKKOOKKKKKK');
      if (item === 'top hat') head(10,1,'.KKKKKKKKK','.KBBBBBBDK','.KBUKBKKKK','.KBBBBBBDK',
        '.KRRRRRRVK','KKKKKKKKKKKK');
      if (item === 'crown') head(10,2,'K....K....K','KY..KOK..YK','KOYKYYYKYYK','KYYYYYYYYOK',
        'KYYORRORYOK','KOOOOOOOOK','KKKKKKKKK');
      if (item === 'sailor' || item === 'blue cap') {
        head(7,3,'....KKKKKK','..KKUUWWUUKK','.KUUUUYUUUUBK','.KUUUYBYUUUBK',
          'KKBBBBYBBBBBBK','KBBBBBBBBBBKK','.KKKKKKKKKK');
        if (item === 'blue cap') head(9,5,'BBBBBBBBBBB','BBSBBBBBBBD','BBBBBBBDD');
      }
      if (item === 'flame' || shape === 'drake')
        head(20, 9, '....K','...KOK','...KYYK','....KK','.....K','....KOK','....KOK','....KK');
      if (shape === 'bee') head(12,9, 'KKfKK','KKfKK','bbfbb');
      if (item === 'bell' || item === 'tie') head(10,20, item === 'bell' ? '..KYYK' : 'KRRKKRRK',
        item === 'bell' ? '..KYYK' : 'KVRYYRVK', item === 'bell' ? '.KYYYYK' : '.KK..KK', item === 'bell' ? '.KKOKKK' : '');
      if (item === 'key') {
        head(11,2,'.KKK.KKK','KYOYKYOYK','KYKYKYKYK','.KKYYYKK','...KYK','...KYK');
        head(22,12,'KOK','KYK','KYK','KOK','KK');
      }
      if (item === 'nightcap') head(8,2,'.....KKKK','...KKBBBWKK','..KBBWBWBBBK','.KBBBWBBBWBBKK',
        'KUUUUUUUUUUUKBK','KKKKKKKKKKKKKBK','.............KYK','..............K');
      if (item === 'plume') head(15,1,'....KKK','...KUSK','..KUSSK','.KUSSK','KSSSK','KSSK','KK');
      if (item === 'star' || item === 'light' || item === 'flame')
        head(12,2,'...K','..KYK','KKYWYKK','.KYYYK','..YOY','.K...K');
    }
  }
  return { key: 'residents', pixels, size, frames };
}
