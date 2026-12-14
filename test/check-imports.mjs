import { readFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

export function checkImports(file) {
  const mod = new WebAssembly.Module(readFileSync(file));
  const names = WebAssembly.Module.exports(mod).map(e=>e.name);
  for (const name of ['wc_init','wc_render','wc_get_info','wc_alloc','wc_free','memory']) {
    if (!names.includes(name)) throw new Error(file+': missing '+name);
  }
  for (const {module,name} of WebAssembly.Module.imports(mod)) {
    if (!(module==='gl' || module==='wasi_snapshot_preview1' ||
          (module==='env' && name.startsWith('wc_') && name!=='wc_frame_yield'))) {
      throw new Error(file+': unexpected import '+module+'.'+name);
    }
  }
}

if (import.meta.url===pathToFileURL(process.argv[1]).href) checkImports(process.argv[2]);
