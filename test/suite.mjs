// The same assertions run against the packed carts in both reference hosts.
export async function suite(boot) {
  function check(condition, message) {
    if (!condition) throw new Error(message);
  }
  function frame(host) {
    const gl = host.getGlContext();
    const {width, height} = host.getInfo();
    const image = new Uint8Array(width*height*4);
    const read = () => gl.readPixels(0,0,width,height,gl.RGBA,gl.UNSIGNED_BYTE,image);
    if (!host.withRenderedFrame?.(read)) read();
    const error = gl.getError();
    check(!error, 'GL error ' + error);
    return (x,y) => image.slice(((height-1-y)*width+x)*4, ((height-1-y)*width+x)*4+3).join();
  }
  function count(pixel, x, y, w, h, color) {
    let n = 0;
    for (let j=y; j<y+h; j++) for (let i=x; i<x+w; i++) n += pixel(i,j) === color;
    return n;
  }

  const cart = await boot('probe');
  const value = cart.instance.exports.observe;
  const see = (idx, expected) => check(value(idx)===expected,
    'probe['+idx+'] expected '+expected+' got '+value(idx));
  const step = (buttons=0) => {
    const {audio} = cart.runFrame([{}, {}, {}, {connected:true,buttons,leftX:16384,leftTrigger:32767}]);
    check(audio.length===1600 && audio.every(Number.isFinite),'stereo audio frame');
    return Math.max(...audio);
  };
  check(step()===0, 'silent before playback');
  [1,1,0,1,1,17].forEach((n,i)=>see(i,n));
  see(22,0); see(24,1);
  const pixel = frame(cart);
  check(pixel(2,2)==='29,191,73' && pixel(12,12)==='0,0,0','PNG through render texture');
  check(pixel(80,12)==='255,0,255' && pixel(101,12)==='1,0,42','custom shader and background');
  check(pixel(110,8)==='0,255,0','ES 100 helper functions');
  check(pixel(160,90)==='230,41,55','indexed mesh before 2D batch');
  cart.blur();
  cart.keyDown(4,0);
  cart.wheel(0,120);
  cart.setPointer(0,35,50,1,true);
  cart.setPointer(1,25,28,1,true);
  check(step(1)>.1, 'sound effect');
  [1,0,65,97,1,0,50,100,35,50,1,100,1,25,17].forEach((n,i)=>see(6+i,n));
  see(23,0);
  cart.focus();
  cart.textInput('é');
  cart.keyUp(4,0);
  step();
  [0,1,0,233,0,1].forEach((n,i)=>see(i+6,n));
  see(16,0); see(17,0);
  see(23,1);
  for (let i=4; i<40; i++) {
    check(step()>.1, 'music at frame '+i);
    see(4,i);
  }
  check(step()===0,'device stopped');
  see(20,650);
  check(frame(cart)(101,12)==='40,0,42','local state across yields');
  cart.keyDown(41,0);
  cart.runFrame([]);
  cart.runFrame([]);
  see(21,1);
  const reload = await boot('probe',cart.getSaveData());
  reload.runFrame([]);
  check(reload.instance.exports.observe(2)===1,'save reload');
  console.log('PASS input, timing, PNG, shaders, FBO, sound, music, save reload and loop exit');

  for (const name of ['basic','camera','orbit','direct','zig']) {
    const h = await boot(name);
    if (name==="direct") h.keyDown(44,0);
    h.runFrame([]);
    const p = frame(h);
    if (name==="direct") check(p(40,225)==="0,228,48","direct frame zero input");
    if (name==='basic') {
      check(p(0,0)==='245,245,245' && count(p,190,200,430,20,'200,200,200')>300,'upstream text');
    } else if (name==='camera') {
      check(count(p,350,175,100,100,'230,41,55')>1000,'upstream 3D cube');
    } else {
      for (let i=0; i<18; i++) h.runFrame([]);
      const q = frame(h);
      if (name==='orbit') {
        check(p(400,225)==='255,203,0','3D sphere');
        check(count(p,28,24,130,36,'245,245,245')>300,'font luminance and alpha');
        let changed = 0;
        for(let y=60;y<380;y+=4) for(let x=150;x<650;x+=4) changed += p(x,y)!==q(x,y);
        check(changed>150,'3D rotation');
      } else {
        const x = name==='direct'? 40 : 24;
        check(p(x,225)!==p(0,0) && q(x,225)===p(0,0),'direct callback motion');
      }
    }
    console.log('PASS '+name);
  }
}
