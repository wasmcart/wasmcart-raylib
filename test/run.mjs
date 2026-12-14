import { CartHost } from 'wasmcart';
import { chromium } from 'playwright';
import { readFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { suite } from './suite.mjs';

console.log('Node / GLES');
await suite(async (name, saveData) => {
  const path = 'dist/'+name;
  const mod = new WebAssembly.Module(readFileSync(path+'.wasm'));
  for (const {module,name} of WebAssembly.Module.imports(mod)) {
    if (!(module==='gl' || module==='wasi_snapshot_preview1' ||
          (module==='env' && name.startsWith('wc_') && name!=='wc_frame_yield'))) {
      throw new Error('unexpected import '+module+'.'+name);
    }
  }
  const host = new CartHost();
  await host.load(path+'.wasc',{saveData});
  host.setFixedStep(1000/60);
  return host;
});

console.log('Chromium / WebGL2');
const server = createServer((req,res) => {
  if (req.url==='/') {
    res.setHeader('Content-Type','text/html');
    return res.end('<script type="importmap">{"imports":{"fflate":"/node_modules/fflate/esm/browser.js"}}</script>');
  }
  const url = new URL(req.url,'http://localhost').pathname;
  if (!/^\/(dist|node_modules|test)\/[\w./-]+$/.test(url) || url.includes('..')) {
    res.writeHead(404).end();
    return;
  }
  try {
    const bytes = readFileSync('.'+url);
    res.setHeader('Content-Type',url.endsWith('.wasc')?'application/octet-stream':'text/javascript');
    res.end(bytes);
  } catch { res.writeHead(404).end(); }
});
await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
let browser;
try {
  browser = await chromium.launch({args:['--enable-unsafe-swiftshader']});
  const page = await browser.newPage();
  page.on('console',m=>console.log(m.text()));
  await page.goto('http://127.0.0.1:'+server.address().port+'/');
  await page.evaluate(async ()=>{
    const {CartHostWeb} = await import('/node_modules/wasmcart/web.js');
    const {suite} = await import('/test/suite.mjs');
    await suite(async (name,saveData)=>{
      const h = new CartHostWeb();
      const canvas = document.createElement('canvas');
      canvas.width = name==='probe'?320:800;
      canvas.height = name==='probe'?180:450;
      const glBackend = canvas.getContext('webgl2',{alpha:false,antialias:false,stencil:true});
      if (!glBackend) throw new Error('WebGL2 unavailable');
      await h.load('/dist/'+name+'.wasc',{saveData,glBackend});
      h.setFixedStep(1000/60);
      return h;
    });
  });
} finally {
  await browser?.close();
  server.close();
}
