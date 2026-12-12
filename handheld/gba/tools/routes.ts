import sharp from 'sharp';
import { writeFileSync } from 'node:fs';
import { quantize, writeBmp4, writeBmp8 } from '../../../scripts/handheld/image';

const out = process.argv[2];
const json = (key: string, data: object) => writeFileSync(out + '/' + key + '.json', JSON.stringify(data)+'\n');

// Compose the existing scenery into a quiet, seamless strip behind the playfield.
// Leave the top 16 display lines dark for a steady HUD even when scrolling.
async function scene(key: string, layers: string[], tint: string) {
  const pieces = await Promise.all(layers.map(async name => ({
    input: await sharp('public/assets/bg/'+name+'.png').resize(128,160,{fit:'fill',kernel:'nearest'}).png().toBuffer(),
  })));
  const left = await sharp({create:{width:128,height:160,channels:4,background:'#799ebb'}})
    .composite([...pieces,{input:Buffer.from('<svg width="128" height="160"><rect width="128" height="160" opacity=".34" fill="'+tint+'"/></svg>')}])
    .png().toBuffer();
  const raw = await sharp({create:{width:256,height:256,channels:4,background:'#10152a'}})
    .composite([{input:left,top:48,left:0},{input:await sharp(left).flop().png().toBuffer(),top:48,left:128},
      {input:{create:{width:256,height:19,channels:4,background:'#10152a'}},top:48,left:0}])
    .raw().toBuffer();
  const image=quantize(raw,key==='foundry'?10:12);
  const ink=(hex:number)=>image.palette.push({r:hex>>16,g:(hex>>8)&255,b:hex&255})-1;
  const rect=(x:number,y:number,w:number,h:number,c:number)=>{
    for(let i=y;i<y+h;i++) for(let j=x;j<x+w;j++) image.indices[(i+48)*256+(j&255)]=c;
  };
  if(key==='foundry') {
    const night=ink(0x313460), sunset=ink(0x754572), iron=ink(0x1e1c3b);
    const warm=ink(0xe18446), lit=ink(0xffcc75), steel=ink(0x474467);
    rect(0,19,256,51,night);
    rect(0,59,256,16,sunset);
    for(let j=1;j<60;j++) rect(47*j,22+(j*37)%32,1,1,j%4?steel:lit);
    // Chimneys at changing heights with furnace windows and riveted crossbeams.
    for(const [x,y,w] of [[3,46,12],[27,56,21],[58,31,14],[88,60,26],[131,49,18],[166,40,11],[185,57,20],[222,33,16]]) {
      rect(x,y,w,98-y,iron); rect(x+1,y,2,98-y,steel);
      rect(x-2,y,w+4,4,iron); rect(x-2,y+1,w+4,1,steel);
      for(let j=y+8;j<90;j+=13) rect(x+4,j,w-7,3,j%2?warm:steel);
    }
    for(const y of [78,98,144]) {
      rect(0,y,256,5,iron); rect(0,y,256,1,steel);
      for(let x=1;x<256;x+=12) rect(x,y+2,2,1,steel);
    }
  } else {
    const dawn=key==='orchard';
    const blue=ink(dawn?0xc56940:0x4994bb), mist=ink(dawn?0xffb65b:0x89cdd5);
    const white=ink(dawn?0xffdf85:0xc0eddf), sun=ink(0xfff0aa);
    for(let y=19;y<88;y++) for(let x=0;x<256;x++) {
      const i=(y+48)*256+x;
      const color=image.palette[image.indices[i]];
      if(color.r>color.b && color.g>80) image.indices[i]=y<45?blue:mist;
    }
    for(let y=-11;y<=11;y++) {
      const half=Math.floor(Math.sqrt(123-y*y));
      rect((dawn?185:64)-half,36+y,2*half+1,1,sun);
    }
    for(const [x,y] of [[4,33],[65,48],[131,30],[185,46],[223,38]]) {
      rect(x,y,38,3,white); rect(x+9,y-3,17,3,white);
      rect(x+13,y-5,9,2,white); rect(x-5,y+5,29,1,white);
    }
  }
  writeBmp8(out+'/'+key+'.bmp',256,256,image);
  json(key,{type:'regular_bg',bpp_mode:'bpp_4',colors_count:16});
}

async function main() {
  await scene('canopy',['forest_sky','forest_mountains','forest_trees'],'#126074');
  await scene('orchard',['forest_sky','forest_trees'],'#ad5b26');
  await scene('foundry',['factory_sky','factory_mid'],'#262350');
  // One shared palette for all scenery tiles, ladders and moving lifts.
  const palette = ['000000','18182e','472441','844030','d67539','ffd16b','fff8cf','377152','8dd841','ecfa73','40587b','7ea6b5','9cf8f1','e73c39','ffc337','21434c']
    .map(hex=>({r:parseInt(hex.slice(0,2),16),g:parseInt(hex.slice(2,4),16),b:parseInt(hex.slice(4),16)}));
  const indices = new Uint8Array(32*5*16);
  for(let t=0;t<5;t++) for(let y=0;y<16;y++) for(let x=0;x<32;x++) {
    let c=1;
    if(t===0) {
      if(y===1) c=9;
      if(y>=2 && y<=4) c=y===4 ? 7 : 8;
      if(y>4 && y<14) c=2+((x+y*2)%13<8?1:0);
      if(y>=4 && y<5+((x>>2)%3)) c=7;
      if(y===9 && (x%12)<5) c=4;
      if(y===15) c=0;
    } else if(t===1) {
      if(y>11) c=0;
      else if(y>0 && y<11 && x%16!==0) c=y===1?5:y<5?4:y<9?3:2;
      if(y===4 && x%16===4) c=6;
    } else if(t===2 || t===3) {
      if(y>12) c=0;
      else if(y>0 && y<12) c=y<3?12:y<5?11:10;
      if(y>=6 && y<11) c=((x+y)>>2)%2 ? 1 : t===2?14:12;
      if(y===4 && x%16===3) c=1;
    } else {
      c=0;
      if(x>=9 && x<=22 && y%8<=3) c=y%8===1?5:2;
      if((x>=8&&x<=10)||(x>=21&&x<=23)) c=x===9||x===22?4:1;
    }
    indices[y*160+t*32+x]=c;
  }
  writeBmp4(out+'/ledges.bmp',160,16,{indices,palette});
  json('ledges',{type:'sprite',width:32,height:16,bpp_mode:'bpp_4'});
  const jewel=[
    '0000006000000000','0000066600000000','0000006000000000','0001111111111000',
    '0016666666666100','016cc666cccc6610','0166bcccccbb6610','0166666666666610',
    '001c6bc66cb6c100','0001c6b66b6c1000','00001c6666c10000','000001c66c100000',
    '0000001cc1000000','0000000110000600','0000000000006660','0000000000000600',
  ];
  palette[11]={r:0,g:93,b:245};
  palette[12]={r:0,g:214,b:255};
  writeBmp4(out+'/gem_blue.bmp',16,16,{indices:Uint8Array.from(jewel.join('').split('').map(n=>parseInt(n,16))),palette});
  json('gem_blue',{type:'sprite',width:16,height:16,bpp_mode:'bpp_4'});
  for(const name of ['barrel']) {
    const rgba=await sharp('public/assets/objects/'+name+'.png').resize(16,16,{fit:'fill',kernel:'nearest'}).ensureAlpha().raw().toBuffer();
    writeBmp4(out+'/'+name+'.bmp',16,16,quantize(rgba,16));
    json(name,{type:'sprite',width:16,height:16,bpp_mode:'bpp_4'});
  }
}
main().catch(err=>{ console.error(err); process.exitCode=1; });
