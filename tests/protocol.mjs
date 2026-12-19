import {readFileSync} from 'node:fs';
import {randomBytes} from 'node:crypto';
import {createServer, get} from 'node:https';
import {once} from 'node:events';
import {Script} from 'node:vm';
import assert from 'node:assert/strict';

const read = file => readFileSync(new URL('../'+file,import.meta.url),'utf8');
new Script(read('src/WebUi.cpp').split('<script>')[1].split('</script>')[0]);
const sample = JSON.parse(read('SERVER-PROMPT.md').split('```json')[1].split('```')[0]);
assert.equal(sample.schema,1);
const key = randomBytes(32);
const tls = {minVersion:'TLSv1.2',maxVersion:'TLSv1.2',ciphers:'PSK-AES128-GCM-SHA256'};
const server = createServer({...tls,pskCallback:(_,id)=>id==='waage-01'?key:null},
  (req,res)=>{
    assert.equal(req.url,'/v1/inventory');
    res.setHeader('ETag','"42"');
    res.end(JSON.stringify(sample));
  });
server.listen(0,'127.0.0.1');
await once(server,'listening');
function request(identity,psk){
  return new Promise((resolve,reject)=>{
    get({...tls,hostname:'127.0.0.1',port:server.address().port,path:'/v1/inventory',
      agent:false,rejectUnauthorized:false, // Reiner PSK-Test ohne X.509, nur Loopback
      pskCallback:()=>({identity,psk})},async res=>{
        assert.equal(res.socket.getCipher().name,tls.ciphers);
        assert.equal(res.headers.etag,'"42"');
        let body='';
        for await(const part of res)body+=part;
        resolve(JSON.parse(body));
      }).on('error',reject);
  });
}
try {
  assert.deepEqual(await request('waage-01',key),sample);
  await assert.rejects(request('waage-01',randomBytes(32)));
  await assert.rejects(request('gesperrt',key));
  console.log('OK: Status-Skript, Beispielbestand, HTTPS-PSK, falscher Schlüssel, unbekannte ID');
} finally { server.close(); }
