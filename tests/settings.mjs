import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';
import assert from 'node:assert/strict';

const script=readFileSync(new URL('../src/WebUi.cpp',import.meta.url),'utf8').split('<script>')[1].split('</script>')[0];
async function exercise(paired,fallback,approve,path,conflict=false){
  const calls=[];
  let action,resolve;
  const node=()=>({style:{},setAttribute(){},append(){},prepend(){},before(){},querySelector:node});
  const document={querySelector:node,createElement(tag){
    const n=node();
    if(tag==='button'){if(!resolve)resolve=n;action=n;}
    return n;
  }};
  const ctx={document,confirm:()=>approve,setTimeout(){},alert:assert.fail,
    async fetch(url,options){
      if(options?.method==='POST')calls.push(url);
      return {ok:true,json:async()=>({paired,fallback,minutes:5,conflict,reader:true,tag:'UID-1234'})};
    }};
  ctx.window=ctx;
  runInNewContext(script,ctx);
  await new Promise(resolve=>setImmediate(resolve));
  assert.equal(action.textContent,fallback?'Nur auf der Waage entkoppeln':paired?'Von Spulenwerk entkoppeln':'Mit Spulenwerk koppeln');
  assert.equal(resolve.hidden,!conflict);
  assert.deepEqual(calls,[]);
  await (conflict?resolve:action).onclick();
  assert.deepEqual(calls,path?['/api/inventory/'+path]:[]);
}
await exercise(false,false,true,'pair');
await exercise(true,false,false,null);
await exercise(true,false,true,'unpair');
await exercise(true,true,true,'unpair?local=1');
await exercise(true,false,false,null,true);
await exercise(true,false,true,'resolve',true);
console.log('OK: Koppeln, Abbrechen, Entkoppeln und lokale Trennung');
