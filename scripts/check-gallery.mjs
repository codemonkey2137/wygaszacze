import {readFileSync,existsSync} from 'node:fs';
import {resolve,dirname} from 'node:path';
import {fileURLToPath} from 'node:url';
import {spawnSync} from 'node:child_process';
import assert from 'node:assert/strict';
const root=resolve(dirname(fileURLToPath(import.meta.url)),'..');
const read=p=>readFileSync(resolve(root,p),'utf8');
const cat=JSON.parse(read('catalog.json'));
assert.deepEqual(JSON.parse(read('catalog.js').split('window.SAVER_CATALOG = ')[1].trim().replace(/;$/,'')),cat);
assert.equal(new Set(cat.map(x=>x.id)).size,cat.length);
assert.ok(cat.length>=9);
for(const id of ['typewriter','paintmix']) assert.ok(cat.some(e=>e.id===id),id);
for(const e of cat){
 assert.ok(existsSync(resolve(root,e.docs)),e.docs);
 if(e.kind==='docs')continue;
 assert.ok(existsSync(resolve(root,e.preview)),e.preview);
 if(e.kind==='gif'){assert.match(readFileSync(resolve(root,e.preview)).subarray(0,6).toString(),/^GIF8[79]a$/);continue}
}
for(const path of new Set(['index.html',...cat.filter(e=>['live','recorded'].includes(e.kind)).map(e=>e.preview),'Chronolej/tapeta.html'])){
 const html=read(path);
 for(const m of html.matchAll(/<script\b(?![^>]*\bsrc=)[^>]*>([\s\S]*?)<\/script>/gi)){
 const r=spawnSync(process.execPath,['--check','--input-type=module'],{input:m[1],encoding:'utf8'});assert.equal(r.status,0,path+' '+r.stderr)
 }
}
console.log('PASS: offline manifest parity, unique IDs, all catalogue paths, GIF signature, script syntax.');
