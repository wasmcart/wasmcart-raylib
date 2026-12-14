// Use the reference host's directory loader so programs share their original
// resources without embedding hundreds of duplicate archives in the build.
import { CartHost } from 'wasmcart';
import { symlinkSync, mkdtempSync, rmSync } from 'node:fs';
import { resolve } from 'node:path';

const name = process.argv[2];
const root = mkdtempSync('build/start-');
try {
  const category = name.split('_')[0];
  symlinkSync(resolve('.deps/raylib-6.2/examples',category),root+'/assets');
  symlinkSync(resolve(process.env.OUT,name+'.wasm'),root+'/cart.wasm');
  const host = new CartHost();
  await host.load(root);
  host.setFixedStep(1000/60);
  const gl = host.getGlContext();
  for (let i=0; i<4; i++) {
    const {audio} = host.runFrame([{connected:true}]);
    const error = gl.getError();
    if (error) throw new Error(name+' GL error '+error+' at frame '+i);
    if (audio && !audio.every(Number.isFinite)) throw new Error(name+' nonfinite audio');
  }
} finally {
  rmSync(root,{recursive:true,force:true});
}
