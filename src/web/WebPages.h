#pragma once

// HTML/CSS/JavaScript: ausschließlich von WebUi.cpp eingebunden.
const char WIFI_SETUP[] PROGMEM = R"HTML(<!doctype html><html lang=de><meta name=viewport content="width=device-width,initial-scale=1"><title>WLAN einrichten</title><style>body{margin:0;min-height:100vh;display:grid;place-items:center;background:#f4f7fb;font:16px system-ui;color:#102a56}.box{width:min(92vw,430px);background:#fff;border-radius:16px;padding:28px;box-shadow:0 12px 35px #102a5622}h1{margin:0 0 8px}p{color:#64748b}label{display:block;font-size:13px;font-weight:700;margin:18px 0 5px}select,input,button{box-sizing:border-box;width:100%;padding:12px;border-radius:8px;font:inherit}select,input{border:1px solid #cbd5e1}button{margin-top:20px;border:0;background:#2563eb;color:white;font-weight:700;cursor:pointer}.small{font-size:12px;margin-top:15px}</style><main class=box><h1>WLAN einrichten</h1><p>Wähle dein Netzwerk und gib nur das Passwort ein.</p><form id=f><label>Gefundene WLAN-Netzwerke</label><select id=ssid required><option>Lade Netzwerke&hellip;</option></select><label>WLAN-Passwort</label><input id=pass type=password required autocomplete=current-password placeholder="Passwort"><button>Verbinden</button></form><p class=small id=info>Suche nach WLANs&hellip;</p></main><script>const s=document.querySelector('#ssid'),i=document.querySelector('#info');async function scan(){try{let a=await(await fetch('/api/wifi/networks')).json();s.innerHTML=a.length?a.map(n=>`<option value="${n}">${n}</option>`).join(''):'<option>Keine Netzwerke gefunden</option>';i.textContent=a.length+' Netzwerk(e) gefunden'}catch(e){i.textContent='Suche fehlgeschlagen'}}document.querySelector('#f').onsubmit=async e=>{e.preventDefault();i.textContent='Verbindung wird gespeichert, ESP startet neu&hellip;';let r=await fetch('/api/wifi/connect',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid:s.value,password:document.querySelector('#pass').value})});if(!r.ok)i.textContent='Bitte Eingaben prüfen'};scan()</script></html>)HTML";
const char SETTINGS[] PROGMEM = R"HTML(<!doctype html><html lang=de><meta name=viewport content="width=device-width,initial-scale=1"><title>Einstellungen</title><style>body{max-width:700px;margin:30px auto;padding:0 18px;background:#f4f7fb;font:16px system-ui;color:#102a56}.card{background:#fff;padding:22px;margin:16px 0;border-radius:14px;border:1px solid #e2e8f0}h1,h2{margin-top:0}input,select,button{box-sizing:border-box;width:100%;padding:11px;margin:6px 0 12px;font:inherit;border-radius:8px;border:1px solid #cbd5e1}button{background:#2563eb;color:#fff;border:0;font-weight:700;cursor:pointer}a{color:#2563eb}label{font-size:13px;font-weight:bold}.static{display:none}</style><a href=/>&larr; Zur&uuml;ck zur Rollenverwaltung</a><h1>Einstellungen</h1><section class=card><h2>WLAN und IP-Adresse</h2><form id=net><label>WLAN</label><select id=ssid required></select><label>Neues WLAN-Passwort</label><input id=pass type=password placeholder="Leer lassen: gespeichertes Passwort behalten"><label><input id=dhcp type=checkbox checked style="width:auto"> IP automatisch per DHCP beziehen</label><div class=static id=static><label>IP-Adresse</label><input id=ip placeholder="192.168.1.50"><label>Gateway</label><input id=gw placeholder="192.168.1.1"><label>Subnetzmaske</label><input id=mask value="255.255.255.0"></div><button>Netzwerk speichern und neu starten</button></form></section><section class=card><h2>OTA-Firmware-Update</h2><p>Eine in PlatformIO erzeugte Datei <code>firmware.bin</code> auswählen.</p><form id=ota><input id=file type=file accept=.bin required><button>Update installieren</button></form><p id=msg></p></section><script>const $=s=>document.querySelector(s);async function scan(){let a=await(await fetch('/api/wifi/networks')).json();$('#ssid').innerHTML=a.map(x=>`<option>${x}</option>`).join('')}$('#dhcp').onchange=e=>$('#static').style.display=e.target.checked?'none':'block';$('#net').onsubmit=async e=>{e.preventDefault();let o={ssid:$('#ssid').value,password:$('#pass').value,dhcp:$('#dhcp').checked,ip:$('#ip').value,gw:$('#gw').value,mask:$('#mask').value};await fetch('/api/settings/network',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(o)});$('#msg').textContent='Gespeichert – ESP startet neu.'};$('#ota').onsubmit=async e=>{e.preventDefault();let d=new FormData();d.append('firmware',$('#file').files[0]);$('#msg').textContent='Update wird übertragen…';let r=await fetch('/api/ota',{method:'POST',body:d});$('#msg').textContent=r.ok?'Update erfolgreich – ESP startet neu.':'Update fehlgeschlagen'};scan()</script>)HTML";
const char INDEX[] PROGMEM = R"HTML(<!doctype html><html lang=de><meta name=viewport content="width=device-width,initial-scale=1"><title>Filament Scale</title><style>:root{--bg:#f4f7fb;--ink:#14213d;--muted:#64748b;--brand:#2563eb;--green:#059669;--line:#e2e8f0}*{box-sizing:border-box}body{margin:0;background:var(--bg);font:15px system-ui,-apple-system,Segoe UI,sans-serif;color:var(--ink)}header{background:linear-gradient(120deg,#102a56,#2563eb);color:#fff;padding:34px max(22px,calc((100vw - 1040px)/2));display:flex;justify-content:space-between;align-items:center}h1{margin:0;font-size:28px;letter-spacing:-.5px}header p{margin:5px 0 0;opacity:.78}.pill{background:#ffffff24;padding:8px 12px;border-radius:99px;font-size:13px}.wrap{max-width:1040px;margin:25px auto;padding:0 18px}.grid{display:grid;grid-template-columns:340px 1fr;gap:20px}.card{background:#fff;border:1px solid var(--line);border-radius:15px;padding:21px;box-shadow:0 8px 24px #1e293b09}h2{font-size:17px;margin:0 0 16px}label{font-weight:650;font-size:13px;display:block;margin:12px 0 5px}input{width:100%;padding:11px 12px;border:1px solid #cbd5e1;border-radius:8px;font:inherit;outline:none}input:focus{border-color:var(--brand);box-shadow:0 0 0 3px #2563eb1c}button{border:0;border-radius:8px;padding:10px 13px;font:inherit;font-weight:650;cursor:pointer;background:var(--brand);color:#fff}.save{width:100%;margin-top:18px}.ghost{color:var(--brand);background:#eff6ff}.danger{color:#dc2626;background:#fef2f2}.tablewrap{overflow:auto}table{width:100%;border-collapse:collapse}th{text-align:left;color:var(--muted);font-size:12px;text-transform:uppercase;letter-spacing:.04em;padding:0 9px 10px}td{padding:13px 9px;border-top:1px solid var(--line)}.mat{font-weight:750;color:var(--brand)}.weight{font-variant-numeric:tabular-nums;font-weight:700}.actions{white-space:nowrap}.actions button{padding:7px 9px;margin-left:4px;font-size:13px}.empty{text-align:center;padding:36px;color:var(--muted)}#toast{position:fixed;right:20px;bottom:20px;background:#102a56;color:#fff;padding:12px 16px;border-radius:8px;opacity:0;transform:translateY(12px);transition:.2s}@media(max-width:720px){header{padding:24px 18px}.grid{grid-template-columns:1fr}.pill{display:none}}</style><header><div><h1>Filament Scale</h1><p>Rollenverwaltung &middot; ESP32</p></div><span class=pill id=status>Verbinde&hellip;</span></header><main class=wrap><div class=grid><section class=card><h2 id=formTitle>Neue Rolle anlegen</h2><form id=form><label>Eindeutige ID</label><input id=id name=id required placeholder="z. B. UID-04A1B2C3"><label>Material</label><input id=material name=material required placeholder="z. B. PLA"><label>Hersteller</label><input id=maker name=maker required placeholder="z. B. Prusament"><button class=save>Speichern</button><button type=button id=cancel class="ghost save" hidden>Abbrechen</button></form></section><section class=card><h2>Gespeicherte Rollen <span id=count></span></h2><div class=tablewrap><table><thead><tr><th>ID</th><th>Material</th><th>Hersteller</th><th>Letztes Gewicht</th><th>Aktion</th></tr></thead><tbody id=rows></tbody></table></div></section></div></main><div id=toast></div><script>const $=s=>document.querySelector(s),form=$('#form'),rows=$('#rows');let data=[];const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));function note(s){let t=$('#toast');t.textContent=s;t.style.opacity=1;t.style.transform='none';setTimeout(()=>{t.style.opacity=0;t.style.transform='translateY(12px)'},2500)}function reset(){form.reset();$('#id').readOnly=false;$('#formTitle').textContent='Neue Rolle anlegen';$('#cancel').hidden=true}function render(){rows.innerHTML=data.length?data.map((r,i)=>`<tr><td>${esc(r.id)}</td><td class=mat>${esc(r.material)}</td><td>${esc(r.maker)}</td><td class=weight>${Number(r.weight).toFixed(1)} g</td><td class=actions><button class=ghost onclick="edit(${i})">Bearbeiten</button><button onclick="weigh('${encodeURIComponent(r.id)}')">Wiegen</button><button class=danger onclick="removeRoll('${encodeURIComponent(r.id)}')">Löschen</button></td></tr>`).join(''):'<tr><td class=empty colspan=5>Noch keine Rollen gespeichert.</td></tr>';$('#count').textContent=`(${data.length})`}async function load(){try{let r=await fetch('/api/rolls',{cache:'no-store'});data=await r.json();render();$('#status').textContent='System online'}catch(e){$('#status').textContent='Keine Verbindung'}}async function edit(i){let r=data[i];$('#id').value=r.id;$('#id').readOnly=true;$('#material').value=r.material;$('#maker').value=r.maker;$('#formTitle').textContent='Rolle bearbeiten';$('#cancel').hidden=false;scrollTo({top:0,behavior:'smooth'})}form.onsubmit=async e=>{e.preventDefault();let r=await fetch('/api/roll',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(Object.fromEntries(new FormData(form)))});if(r.ok){note('Rolle gespeichert');reset();load()}else note('Speichern fehlgeschlagen')};$('#cancel').onclick=reset;async function removeRoll(id){if(confirm('Diese Rolle wirklich löschen?')){await fetch('/api/roll?id='+id,{method:'DELETE'});note('Rolle gelöscht');load()}}async function weigh(id){await fetch('/api/weigh?id='+id,{method:'POST'});note('Gewicht übernommen');load()}load();setInterval(load,10000)</script></html>)HTML";
const char MAKER_DEFAULTS[] PROGMEM = R"HTML(<script>(()=>{const s=document.querySelector('#maker');if(!s)return;const base=['eSUN','Prusament','Bambu Lab','Polymaker','Sunlu','Anycubic','Creality'];const add=()=>base.forEach(x=>{if(![...s.options].some(o=>o.value===x)){let o=document.createElement('option');o.value=o.textContent=x;s.append(o)}});new MutationObserver(add).observe(s,{childList:true});add()})()</script>)HTML";
const char CUSTOM_GUARD[] PROGMEM = R"HTML(<script>(()=>{for(const s of [document.querySelector('#material'),document.querySelector('#maker')]){if(!s)continue;const add=()=>{if(![...s.options].some(o=>o.value==='__custom__')){let o=document.createElement('option');o.value='__custom__';o.textContent='+ Eigenes '+(s.id==='material'?'Material':'Hersteller')+' hinzufuegen';s.append(o)}};new MutationObserver(add).observe(s,{childList:true});add()}})()</script>)HTML";
const char ID_VISIBILITY[] PROGMEM = R"HTML(<script>(()=>{const id=document.querySelector('#id'),label=id&&id.previousElementSibling;if(!id||!label)return;const hide=()=>{id.required=false;id.hidden=true;label.hidden=true};hide();const old=window.edit;window.edit=i=>{old(i);id.hidden=false;label.hidden=false};document.querySelector('#cancel').addEventListener('click',hide);document.querySelector('#form').addEventListener('submit',()=>setTimeout(hide,50))})()</script>)HTML";
const char MATERIAL_PLUS[] PROGMEM = R"HTML(<script>(()=>{const s=document.querySelector('#material');if(!s)return;const add=()=>{if(![...s.options].some(o=>o.value==='PLA+')){let o=document.createElement('option');o.value=o.textContent='PLA+';s.insertBefore(o,s.options[1]||null)}};new MutationObserver(add).observe(s,{childList:true});add()})()</script>)HTML";
const char STATUS_EXTRA[] PROGMEM = R"HTML(<script>(()=>{const live=document.querySelector('.live');if(!live)return;live.insertAdjacentHTML('beforeend','<div class="card metric"><small>UHRZEIT</small><b id="ntpTime">--:--</b></div><div class="card metric"><small>BATTERIE</small><b id="battery">🔋 -- %</b></div>');async function updateExtra(){try{let s=await(await fetch('/api/status',{cache:"no-store"})).json();document.querySelector('#ntpTime').textContent=s.time;document.querySelector('#battery').textContent='🔋 '+s.battery+' % · '+s.voltage+' V'}catch(e){}}updateExtra();setInterval(updateExtra,5000)})()</script>)HTML";
const char COLOR_FIELD[] PROGMEM = R"HTML(<script>(()=>{const f=document.querySelector('#form'),mat=document.querySelector('#material'),maker=document.querySelector('#maker'),id=document.querySelector('#id');if(!f)return;let label=document.createElement('label');label.textContent='Rollenfarbe';let color=document.createElement('input');color.type='color';color.id='color';color.value='#3b82f6';label.append(color);f.append(label);const oldEdit=window.edit;window.edit=i=>{oldEdit(i);color.value=data[i].color||'#3b82f6'};f.onsubmit=async e=>{e.preventDefault();let customMat=document.querySelector('#materialCustom'),customMaker=document.querySelector('#makerCustom');let material=mat.value==='__custom__'?customMat.value.trim():mat.value;let manufacturer=maker.value==='__custom__'?customMaker.value.trim():maker.value;if(!material||!manufacturer){alert('Bitte Material und Hersteller wählen.');return}let r=await fetch('/api/roll',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id:id.value.trim(),material:material,maker:manufacturer,color:color.value})});if(!r.ok){alert('Speichern fehlgeschlagen');return}f.reset();color.value='#3b82f6';load()}})()</script>)HTML";
const char DASHBOARD3[] PROGMEM = R"HTML(<!doctype html><html lang=de><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>Filament Scale</title><style>body{font:15px system-ui;margin:0;background:#f5f7fb;color:#102a56}header{padding:20px;background:#173b78;color:#fff;display:flex;justify-content:space-between}.wrap{max-width:1050px;margin:20px auto;padding:0 16px}.cards,.grid{display:grid;gap:14px}.cards{grid-template-columns:repeat(5,1fr)}.grid{grid-template-columns:330px 1fr}.card{background:#fff;border-radius:12px;padding:16px;border:1px solid #dce4f0}small{color:#64748b;font-weight:bold}b{display:block;font-size:19px;margin-top:6px}label{display:block;margin-top:10px;font-size:13px;font-weight:bold}input,select,button{width:100%;box-sizing:border-box;padding:10px;border-radius:7px;border:1px solid #cbd5e1;font:inherit}button{margin-top:13px;background:#2563eb;color:#fff;border:0;font-weight:bold}.circle{display:inline-block;width:15px;height:15px;border-radius:50%;vertical-align:middle;margin-right:7px;border:1px solid #aaa}table{width:100%;border-collapse:collapse}td,th{padding:10px;border-bottom:1px solid #e4e8ef;text-align:left}.actions button{width:auto;margin:0 2px;padding:6px}@media(max-width:760px){.cards,.grid{grid-template-columns:1fr}.grid{display:block}.card{margin-bottom:12px}}</style><header><div><b>Filament Scale</b><small style="color:#dbeafe">ESP32 Rollenverwaltung</small></div><a href=/settings style="color:white">Einstellungen</a></header><main class=wrap><section class=cards><div class=card><small>UHRZEIT</small><b id=time>--:--</b></div><div class=card><small>BATTERIE</small><b id=bat>🔋 --</b></div><div class=card><small>GEWICHT</small><b id=weight>-- g</b></div><div class=card><small>AKTIVE ROLLE</small><b id=active>--</b></div><div class=card><small>IP</small><b id=ip>--</b></div></section><section class=grid><div class=card><h2 id=title>Rolle anlegen</h2><form id=f><label>Rollenfarbe</label><input id=color type=color value=#3b82f6><label>Material</label><select id=mat><option>PLA</option><option>PLA+</option><option>PETG</option><option>ABS</option><option>ASA</option><option>TPU</option><option>PA</option><option>PC</option><option value=own>Eigenes Material …</option></select><input id=ownMat hidden placeholder="Eigenes Material"><label>Hersteller</label><select id=maker></select><input id=ownMaker hidden placeholder="Eigener Hersteller"><button>Speichern</button><button type=button id=cancel hidden>Abbrechen</button></form></div><div class=card><h2>Gespeicherte Rollen</h2><table><thead><tr><th>Rolle</th><th>Material</th><th>Hersteller</th><th>Gewicht</th><th></th></tr></thead><tbody id=rows></tbody></table></div></section></main><script>const $=s=>document.querySelector(s);let data=[],editId='';const esc=x=>String(x).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));function options(sel,v,own){sel.innerHTML=v.map(x=>`<option>${esc(x)}</option>`).join('')+`<option value=own>Eigenes ${own} …</option>`}function formReset(){editId='';$('#f').reset();$('#ownMat').hidden=$('#ownMaker').hidden=true;$('#title').textContent='Rolle anlegen';$('#cancel').hidden=true}function render(){let makers=[...new Set(['eSUN','Prusament','Bambu Lab','Polymaker',...data.map(x=>x.maker)])];options($('#maker'),makers,'Hersteller');$('#rows').innerHTML=data.map(r=>`<tr><td><i class=circle style="background:${esc(r.color||'#3b82f6')}"></i>${esc(r.id)}</td><td>${esc(r.material)}</td><td>${esc(r.maker)}</td><td>${(+r.weight).toFixed(1)} g</td><td class=actions><button onclick="edit('${encodeURIComponent(r.id)}')">Bearbeiten</button></td></tr>`).join('')}async function load(){data=await(await fetch('/api/rolls')).json();render()}async function stat(){let s=await(await fetch('/api/status')).json();$('#time').textContent=s.time;$('#bat').textContent='🔋 '+s.battery+' %';$('#weight').textContent=s.weight+' g';$('#active').textContent=s.id||'--';$('#ip').textContent=s.ip}window.edit=id=>{let r=data.find(x=>x.id===decodeURIComponent(id));editId=r.id;$('#title').textContent='Rolle bearbeiten';$('#color').value=r.color||'#3b82f6';$('#mat').value=r.material;options($('#maker'),[...new Set(data.map(x=>x.maker))],'Hersteller');$('#maker').value=r.maker;$('#cancel').hidden=false};$('#mat').onchange=e=>$('#ownMat').hidden=e.target.value!=='own';$('#maker').onchange=e=>$('#ownMaker').hidden=e.target.value!=='own';$('#cancel').onclick=formReset;$('#f').onsubmit=async e=>{e.preventDefault();let material=$('#mat').value==='own'?$('#ownMat').value:$('#mat').value,maker=$('#maker').value==='own'?$('#ownMaker').value:$('#maker').value;if(!material||!maker)return alert('Material und Hersteller eingeben.');await fetch('/api/roll',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id:editId,material,maker,color:$('#color').value})});formReset();load()};load();stat();setInterval(()=>{load();stat()},5000)</script></html>)HTML";
const char SETTINGS_EXT[] PROGMEM = R"HTML(<script>(()=>{let ota=document.querySelector('#ota'),msg=document.querySelector('#msg');let section=document.createElement('section');section.className='card';section.innerHTML='<h2>NTP-Zeitserver</h2><p>Im lokalen Betrieb wird NTP verwendet. Gekoppelte Waagen erhalten die Uhrzeit direkt von Spulenwerk.</p><input id="ntp" value="de.pool.ntp.org"><button id="ntpSave">NTP-Server speichern</button>';document.querySelector('h1').after(section);document.querySelector('#ntpSave').onclick=async()=>{let r=await fetch('/api/settings/ntp',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({server:document.querySelector('#ntp').value})});msg.textContent=r.ok?'NTP-Server gespeichert.':'Speichern fehlgeschlagen.'};ota.onsubmit=async e=>{e.preventDefault();let d=new FormData();d.append('firmware',document.querySelector('#file').files[0]);msg.textContent='Update wird übertragen … Weiterleitung in 20 Sekunden.';let r=await fetch('/api/ota',{method:'POST',body:d});if(r.ok)setTimeout(()=>location.href='/',20000);else msg.textContent='Update fehlgeschlagen.'}})()</script>)HTML";
const char SETTINGS_SYNC[] PROGMEM = R"HTML(<script>(()=>{let b=document.createElement('button');b.textContent='Uhrzeit aktualisieren';document.querySelector('#ntpSave').after(b);b.onclick=async()=>{let r=await(await fetch('/api/settings/ntp/sync',{method:'POST'})).json();document.querySelector('#msg').textContent=r.pending?'Zeit bei Spulenwerk angefordert. Anzeige auf der Startseite prüfen.':r.ok?'Zeit synchronisiert: '+r.time:'Zeitserver nicht erreichbar.'}})()</script>)HTML";
const char SETTINGS_NET[] PROGMEM = R"HTML(<script>(()=>{let p=document.createElement('p');p.id='internetStatus';document.querySelector('h1').after(p);async function update(){let s=await(await fetch('/api/status')).json();p.textContent='Internetstatus: '+(s.internet?'✓ erreichbar':'✕ nicht erreichbar')+' | ESP-Zeit: '+s.time}update();setInterval(update,10000)})()</script>)HTML";
const char SETTINGS_NTP_VALUE[] PROGMEM = R"HTML(<script>(()=>{fetch('/api/settings/ntp').then(r=>r.json()).then(s=>{let n=document.querySelector('#ntp');if(n)n.value=s.server})})()</script>)HTML";
const char SETTINGS_TOUCH[] PROGMEM = R"HTML(<script>(()=>{let section=document.createElement('section'),b=document.createElement('button');section.className='card';section.id='tools';section.innerHTML='<h2>Tools</h2><p>Kalibriert die Touchpositionen dauerhaft für dieses LCD.</p>';b.textContent='Touchscreen kalibrieren';b.onclick=async()=>{if(!confirm('Die Kalibrierung wird auf dem LCD gestartet.'))return;await fetch('/api/touch/calibrate',{method:'POST'});document.querySelector('#msg').textContent='Bitte die vier Fadenkreuze auf dem LCD nacheinander berühren.'};section.append(b);document.querySelector('#ota').closest('.card').before(section)})()</script>)HTML";
const char SETTINGS_WEIGHT_FORMAT[] PROGMEM = R"HTML(<script>(()=>{let tools=document.querySelector('#tools');if(!tools)return;let box=document.createElement('div');box.id='weightFormat';box.innerHTML='<label>Gewichtsanzeige</label><select id="weightDecimals"><option value="1">Eine Nachkommastelle (z. B. 123,4 g)</option><option value="0">Ganze Gramm (z. B. 123 g)</option></select><button id="weightDecimalsSave">Rundung speichern</button>';tools.append(box);let select=document.querySelector('#weightDecimals'),msg=document.querySelector('#msg');fetch('/api/settings/weight-format').then(r=>r.json()).then(x=>select.value=x.decimals);document.querySelector('#weightDecimalsSave').onclick=async()=>{let r=await fetch('/api/settings/weight-format',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({decimals:Number(select.value)})});msg.textContent=r.ok?'Rundung gespeichert.':'Speichern fehlgeschlagen.'}})()</script>)HTML";
// Separater Tools-Baustein: lädt den Zustand einmalig und speichert per AJAX.
// Die Texte werden aus lang_de.h eingebunden; lang_en.h enthält das Gegenstück.
const char SETTINGS_LED[] PROGMEM = R"HTML(
<style>
#rgbLedControl{border-top:1px solid #e2e8f0;margin-top:16px;padding-top:18px}
#rgbLedControl label{display:flex;align-items:center;gap:12px;font-size:15px;cursor:pointer}
#rgbLedEnabled{appearance:none;position:relative;flex:none;width:44px;height:26px;margin:0;padding:0;border:0;border-radius:20px;background:#94a3b8;cursor:pointer}
#rgbLedEnabled:checked{background:#2563eb}
#rgbLedEnabled::after{content:"";position:absolute;top:3px;left:3px;width:20px;height:20px;border-radius:50%;background:white;transition:transform .15s}
#rgbLedEnabled:checked::after{transform:translateX(18px)}
#rgbLedEnabled:focus-visible{outline:3px solid #93c5fd;outline-offset:3px}
#rgbLedEnabled:disabled{opacity:.55;cursor:wait}
#rgbLedControl p{font-size:13px;color:#64748b}
#rgbLedControl .rgbColorRow{display:flex;justify-content:space-between;gap:14px}
#rgbLedControl input[type=color]{width:52px;height:42px;padding:3px;margin:0;border-radius:12px;cursor:pointer}
</style>
<script>
(() => {
  const tools = document.querySelector('#tools');
  if (!tools) return;
  const text = JSON.parse(document.querySelector('#rgbLedTexts').textContent);
  const box = document.createElement('div');
  box.id = 'rgbLedControl';
  box.innerHTML = '<label for="rgbLedEnabled"><input id="rgbLedEnabled" type="checkbox" role="switch" disabled><span id="rgbLedLabel"></span></label><p id="rgbLedDescription"></p><p id="rgbLedStatus" role="status" aria-live="polite"></p><button id="rgbLedRetry" type="button" hidden></button>';
  tools.append(box);
  const toggle = document.querySelector('#rgbLedEnabled');
  const status = document.querySelector('#rgbLedStatus');
  const retry = document.querySelector('#rgbLedRetry');
  const colors = {};
  for (const key of ['idle','read','write']) {
    const label = document.createElement('label');
    label.className = 'rgbColorRow';
    const caption = document.createElement('span');
    caption.textContent = text[key];
    const input = document.createElement('input');
    input.type = 'color';
    input.disabled = true;
    input.id = 'rgbColor' + key;
    label.append(caption,input);
    box.insertBefore(label,status);
    colors[key] = input;
  }
  const save = document.createElement('button');
  save.type = 'button';
  save.textContent = text.saveColors;
  save.disabled = true;
  box.insertBefore(save,status);
  function disableControls(disabled) {
    toggle.disabled = save.disabled = disabled;
    Object.values(colors).forEach(input => input.disabled = disabled);
  }
  function applyState(state) {
    if (typeof state.enabled !== 'boolean') throw new Error('state');
    for (const key of Object.keys(colors)) {
      if (!/^#[0-9a-f]{6}$/i.test(state[key])) throw new Error('color');
    }
    saved = toggle.checked = state.enabled;
    for (const key of Object.keys(colors)) colors[key].value = state[key];
  }
  document.querySelector('#rgbLedLabel').textContent = text.label;
  document.querySelector('#rgbLedDescription').textContent = text.description;
  retry.textContent = text.retry;
  let saved = false;

  async function loadLed() {
    disableControls(true);
    retry.hidden = true;
    status.textContent = text.loading;
    try {
      const response = await fetch('/api/settings/led', {cache: 'no-store'});
      if (!response.ok) throw new Error('load');
      const state = await response.json();
      applyState(state);
      disableControls(false);
      status.textContent = saved ? text.on : text.off;
    } catch (_) {
      status.textContent = text.loadError;
      retry.hidden = false;
    }
  }

  async function saveLed() {
    const enabled = toggle.checked;
    disableControls(true);
    status.textContent = text.saving;
    try {
      const response = await fetch('/api/settings/led', {
        method: 'POST',
        headers: {'Content-Type': 'application/json'},
        body: JSON.stringify({enabled, ...Object.fromEntries(Object.entries(colors).map(([key,input])=>[key,input.value]))})
      });
      if (!response.ok) throw new Error('save');
      const state = await response.json();
      if (state.ok !== true || typeof state.enabled !== 'boolean') throw new Error('state');
      applyState(state);
      status.textContent = saved ? text.on : text.off;
      disableControls(false);
    } catch (_) {
      // Bei verlorener Antwort könnte der ESP bereits gespeichert haben.
      // Deshalb vor weiteren Änderungen den tatsächlichen Zustand neu laden.
      toggle.checked = saved;
      status.textContent = text.saveError;
      retry.hidden = false;
    }
  };
  toggle.onchange = saveLed;
  save.onclick = saveLed;
  retry.onclick = loadLed;
  loadLed();
})();
</script>
)HTML";
const char WEB_WEIGHT_FORMAT[] PROGMEM = R"HTML(<script>(()=>{fetch('/api/settings/weight-format').then(r=>r.json()).then(s=>{let decimals=s.decimals||0,oldRender=window.render;window.render=()=>{oldRender();document.querySelectorAll('#rows tr').forEach((row,i)=>{if(data[i]&&row.cells[3])row.cells[3].textContent=Number(data[i].weight).toFixed(decimals).replace('.',',')+' g'})};window.render()})})()</script>)HTML";
const char SETTINGS_HX711[] PROGMEM = R"HTML(<script>(()=>{let section=document.createElement('section');section.className='card';section.innerHTML='<h2>HX711 kalibrieren</h2><p>Bekanntes Gewicht auflegen und den berechneten Kalibrierwert eintragen.</p><label>Kalibrierwert</label><input id="hxCalibration" type="number" step="0.01"><button id="hxSave">Kalibrierwert speichern</button>';document.querySelector('#ota').closest('.card').before(section);let input=document.querySelector('#hxCalibration'),msg=document.querySelector('#msg');fetch('/api/settings/hx711').then(r=>r.json()).then(x=>input.value=x.factor);document.querySelector('#hxSave').onclick=async()=>{let r=await fetch('/api/settings/hx711',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({factor:Number(input.value)})});msg.textContent=r.ok?'HX711-Kalibrierwert gespeichert und aktiv.':'Ungültiger Kalibrierwert.'}})()</script>)HTML";
const char COLOR_STYLE[] PROGMEM = R"HTML(<style>#color{appearance:none;-webkit-appearance:none;width:54px;height:54px;padding:0;border:3px solid #fff;border-radius:50%;box-shadow:0 0 0 2px #2563eb;cursor:pointer}#color::-webkit-color-swatch-wrapper{padding:0}#color::-webkit-color-swatch{border:0;border-radius:50%}</style>)HTML";
const char WEB_ACTIONS[] PROGMEM = R"HTML(<script>(()=>{const f=document.querySelector('#f');if(!f)return;const editor=f.closest('.card'),title=document.querySelector('#title');f.hidden=true;title.textContent='NFC-Rolle bearbeiten';let read=document.createElement('button');read.type='button';read.textContent='NFC lesen und bearbeiten';read.onclick=async()=>{let r=await(await fetch('/api/nfc/read',{method:'POST'})).json();if(r.id)window.edit(encodeURIComponent(r.id));else alert('Kein NFC-Tag erkannt')};editor.insertBefore(read,f);let box=document.createElement('div');box.hidden=true;box.innerHTML='<button type="button" id="webWeigh">Wiegen</button><button type="button" id="webDelete" style="background:#b91c1c">Löschen</button>';f.append(box);window.deleteRoll=async id=>{if(!confirm('Diese Rolle wirklich löschen?'))return;await fetch('/api/roll?id='+encodeURIComponent(id),{method:'DELETE'});formReset();f.hidden=true;box.hidden=true;title.textContent='NFC-Rolle bearbeiten';load()};const oldRender=window.render;window.render=()=>{oldRender();document.querySelectorAll('#rows tr').forEach((row,i)=>{if(!data[i])return;let b=document.createElement('button');b.textContent='Löschen';b.style.background='#b91c1c';b.onclick=()=>window.deleteRoll(data[i].id);row.querySelector('.actions').append(b)})};const old=window.edit;window.edit=id=>{old(id);f.hidden=false;box.hidden=false;let r=data.find(x=>x.id===decodeURIComponent(id));document.querySelector('#webWeigh').onclick=async()=>{await fetch('/api/weigh?id='+encodeURIComponent(r.id),{method:'POST'});load()};document.querySelector('#webDelete').onclick=()=>window.deleteRoll(r.id)};document.querySelector('#cancel').onclick=()=>{formReset();f.hidden=true;box.hidden=true;title.textContent='NFC-Rolle bearbeiten'};load()})()</script>)HTML";
const char WEB_CUSTOM_OPTIONS[] PROGMEM = R"HTML(<script>(()=>{let makers=[],materials=[];const add=(s,items)=>items.forEach(v=>{if(v&&![...s.options].some(o=>o.value===v)){let o=document.createElement('option');o.value=o.textContent=v;s.insertBefore(o,[...s.options].find(o=>o.value==='own')||null)}});const apply=()=>{add(document.querySelector('#maker'),makers);add(document.querySelector('#mat'),materials)};const previousRender=window.render;window.render=()=>{previousRender();apply()};const previousEdit=window.edit;window.edit=id=>{previousEdit(id);apply();let r=data.find(x=>x.id===decodeURIComponent(id));if(r){document.querySelector('#maker').value=r.maker;document.querySelector('#mat').value=r.material}};fetch('/api/options').then(r=>r.json()).then(o=>{makers=o.makers||[];materials=o.materials||[];apply()})})()</script>)HTML";
const char WEB_EDIT_PRESERVE[] PROGMEM = R"HTML(<script>(()=>{const oldRender=window.render;window.render=()=>{oldRender();if(!editId)return;let r=data.find(x=>x.id===editId);if(!r)return;let maker=document.querySelector('#maker'),mat=document.querySelector('#mat');if(![...maker.options].some(o=>o.value===r.maker)){let o=document.createElement('option');o.value=o.textContent=r.maker;maker.append(o)}if(![...mat.options].some(o=>o.value===r.material)){let o=document.createElement('option');o.value=o.textContent=r.material;mat.insertBefore(o,[...mat.options].find(o=>o.value==='own')||null)}maker.value=r.maker;mat.value=r.material}})()</script>)HTML";
const char WEB_LOCK_EDIT_DROPDOWNS[] PROGMEM = R"HTML(<script>(()=>{const oldRender=window.render;window.render=()=>{if(!editId){oldRender();return}let maker=document.querySelector('#maker'),mat=document.querySelector('#mat'),ownMaker=document.querySelector('#ownMaker'),ownMat=document.querySelector('#ownMat');let state={makerHtml:maker.innerHTML,makerValue:maker.value,matHtml:mat.innerHTML,matValue:mat.value,ownMaker:ownMaker.value,ownMakerHidden:ownMaker.hidden,ownMat:ownMat.value,ownMatHidden:ownMat.hidden};oldRender();maker.innerHTML=state.makerHtml;maker.value=state.makerValue;mat.innerHTML=state.matHtml;mat.value=state.matValue;ownMaker.value=state.ownMaker;ownMaker.hidden=state.ownMakerHidden;ownMat.value=state.ownMat;ownMat.hidden=state.ownMatHidden}})()</script>)HTML";
const char WEB_ACTIVE_HIGHLIGHT[] PROGMEM = R"HTML(<style>#rows tr.active-roll{background:#eff6ff;box-shadow:inset 5px 0 0 var(--roll-color,#2563eb)}#rows tr.active-roll td:first-child{font-weight:700}</style><script>(()=>{const mark=()=>{let id=document.querySelector('#active').textContent;document.querySelectorAll('#rows tr').forEach((row,i)=>{let r=data[i];if(!r)return;let active=r.id===id;row.classList.toggle('active-roll',active);if(active)row.style.setProperty('--roll-color',r.color||'#2563eb')})};const oldRender=window.render;window.render=()=>{oldRender();mark()};setInterval(mark,700)})()</script>)HTML";
const char WEB_SPOOL_WEIGHT[] PROGMEM = R"HTML(<script>(()=>{const f=document.querySelector('#f');let label=document.createElement('label'),input=document.createElement('input');label.textContent='Spulengewicht / Offset (g)';input.id='spoolWeight';input.type='number';input.min='0';input.step='1';input.value='0';label.append(input);f.insertBefore(label,document.querySelector('#mat').previousElementSibling);const oldEdit=window.edit;window.edit=id=>{oldEdit(id);let r=data.find(x=>x.id===decodeURIComponent(id));input.value=r&&r.spoolWeight||0};f.onsubmit=async e=>{e.preventDefault();let material=document.querySelector('#mat').value==='own'?document.querySelector('#ownMat').value:document.querySelector('#mat').value,maker=document.querySelector('#maker').value==='own'?document.querySelector('#ownMaker').value:document.querySelector('#maker').value;if(!editId||!material||!maker)return alert('Bitte eine NFC-Rolle, Material und Hersteller wählen.');let r=await fetch('/api/roll',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id:editId,material,maker,color:document.querySelector('#color').value,spoolWeight:+input.value||0})});if(!r.ok)return alert('Speichern fehlgeschlagen');formReset();f.hidden=true;document.querySelector('#webWeigh').parentElement.hidden=true;document.querySelector('#title').textContent='NFC-Rolle bearbeiten';load()}})()</script>)HTML";
const char WEB_SPOOL_TYPES[] PROGMEM = R"HTML(<script>(()=>{const f=document.querySelector('#f'),weight=document.querySelector('#spoolWeight');let select=document.createElement('select'),label=document.createElement('label');label.textContent='Spulenart';select.id='spoolType';label.append(select);f.insertBefore(label,weight.parentElement);let types=[];const fill=()=>{select.innerHTML=types.map(t=>`<option value="${t.name}">${t.name} – ${t.weight} g</option>`).join('')};const refresh=async()=>{types=await(await fetch('/api/spools')).json();fill()};select.onchange=()=>{let t=types.find(x=>x.name===select.value);if(t)weight.value=t.weight};const oldEdit=window.edit;window.edit=id=>{oldEdit(id);let r=data.find(x=>x.id===decodeURIComponent(id));if(r){if(!types.some(t=>t.name===r.spoolType))types.push({name:r.spoolType,weight:r.spoolWeight});fill();select.value=r.spoolType;weight.value=r.spoolWeight}};f.onsubmit=async e=>{e.preventDefault();let material=document.querySelector('#mat').value==='own'?document.querySelector('#ownMat').value:document.querySelector('#mat').value,maker=document.querySelector('#maker').value==='own'?document.querySelector('#ownMaker').value:document.querySelector('#maker').value;if(!editId||!material||!maker)return alert('Bitte eine NFC-Rolle, Material und Hersteller wählen.');let r=await fetch('/api/roll',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({id:editId,material,maker,color:document.querySelector('#color').value,spoolType:select.value,spoolWeight:+weight.value||0})});if(!r.ok)return alert('Speichern fehlgeschlagen');formReset();f.hidden=true;document.querySelector('#webWeigh').parentElement.hidden=true;document.querySelector('#title').textContent='NFC-Rolle bearbeiten';load()};let card=document.createElement('section');card.className='card';card.innerHTML='<h2>Spulenarten</h2><p>Spulenart und Leergewicht verwalten.</p><form id=spoolForm><label>Spulenart</label><input id=spoolName required placeholder="z. B. Bambu Kunststoff"><label>Spulengewicht (g)</label><input id=spoolValue type=number min=0 step=1 required><button>Spulenart speichern</button></form><div id=spoolList></div>';document.querySelector('.wrap').append(card);const list=async()=>{types=await(await fetch('/api/spools')).json();fill();let box=document.querySelector('#spoolList');box.innerHTML='';types.forEach(t=>{let row=document.createElement('p'),del=document.createElement('button');row.textContent=t.name+' – '+t.weight+' g ';del.textContent='Löschen';del.onclick=async()=>{await fetch('/api/spools?name='+encodeURIComponent(t.name),{method:'DELETE'});list()};row.append(del);box.append(row)})};document.querySelector('#spoolForm').onsubmit=async e=>{e.preventDefault();await fetch('/api/spools',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name:document.querySelector('#spoolName').value,weight:+document.querySelector('#spoolValue').value||0})});e.target.reset();list()};refresh();list()})()</script>)HTML";
const char WEB_SPOOL_NAV[] PROGMEM = R"HTML(<style>header details{position:relative;margin-left:auto}header summary{list-style:none;cursor:pointer;font-size:26px;line-height:22px;padding:2px 8px}header summary::-webkit-details-marker{display:none}header details nav{position:absolute;right:0;top:36px;width:180px;background:#fff;border-radius:8px;padding:7px;box-shadow:0 8px 20px #0004;z-index:5}header details nav a{display:block;color:#102a56!important;padding:10px;text-decoration:none}</style><script>(()=>{document.querySelector('.wrap>section.card:last-child')?.remove();let header=document.querySelector('header');header.querySelector('a[href="/settings"]').style.display='none';let menu=document.createElement('details');menu.innerHTML='<summary>☰</summary><nav><a href="/settings">Einstellungen</a><a href="/spools">Spulenarten</a></nav>';header.append(menu)})()</script>)HTML";
const char SPOOLS_PAGE[] PROGMEM = R"HTML(<!doctype html><html lang=de><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>Spulenarten</title><style>body{max-width:700px;margin:30px auto;padding:0 18px;background:#f5f7fb;font:16px system-ui;color:#102a56}.card{background:#fff;border:1px solid #dce4f0;border-radius:12px;padding:18px;margin:16px 0}input,button{box-sizing:border-box;width:100%;padding:10px;margin:6px 0;border-radius:7px;border:1px solid #cbd5e1;font:inherit}button{background:#2563eb;color:#fff;border:0;font-weight:bold}li{display:flex;justify-content:space-between;gap:12px;padding:10px;border-bottom:1px solid #e4e8ef}li button{width:auto;margin:0;background:#b91c1c}</style><a href=/>&larr; Zurück</a><h1>Spulenarten</h1><section class=card><p>Spulenart und Leergewicht verwalten.</p><form id=f><label>Spulenart</label><input id=name required placeholder="z. B. Bambu Kunststoff"><label>Spulengewicht (g)</label><input id=weight type=number min=0 step=1 required><button>Speichern</button></form></section><section class=card><h2>Gespeicherte Spulenarten</h2><ul id=list></ul></section><script>const $=s=>document.querySelector(s);async function load(){let data=await(await fetch('/api/spools')).json();let list=$('#list');list.innerHTML='';data.forEach(x=>{let li=document.createElement('li'),b=document.createElement('button');li.append(document.createTextNode(x.name+' – '+x.weight+' g'));b.textContent='Löschen';b.onclick=async()=>{await fetch('/api/spools?name='+encodeURIComponent(x.name),{method:'DELETE'});load()};li.append(b);list.append(li)})}$('#f').onsubmit=async e=>{e.preventDefault();await fetch('/api/spools',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({name:$('#name').value,weight:+$('#weight').value||0})});e.target.reset();load()};load()</script></html>)HTML";

const char SETTINGS_TABS[] PROGMEM = R"HTML(
<style>
body{max-width:980px;margin:24px auto;padding:0 20px 28px;color:#152842}
h1{font-size:30px;letter-spacing:-.7px;margin:20px 0 3px}
#internetStatus{font-size:14px;color:#66758a;margin:0 0 20px;line-height:1.55}
#settingsTabList{display:grid;grid-template-columns:repeat(5,minmax(0,1fr));gap:7px;background:#e6edf6;border:1px solid #d5deeb;border-radius:13px;padding:6px;margin:18px 0 0}
#settingsTabList button{width:auto;margin:0;padding:13px 6px;background:transparent;color:#48617f;border:1px solid transparent;border-radius:8px;font-size:14px;white-space:normal;line-height:1.2}
#settingsTabList button[aria-selected=true]{background:#fff;color:#1556c7;border-color:#c5d5ec;box-shadow:0 1px 5px #1f3a5b16}
#settingsTabList button:focus-visible{outline:2px solid #2563eb;outline-offset:2px}
#settingsPanels>[hidden]{display:none!important}
#settingsPanels .card{margin:12px 0;padding:20px 22px}
#settingsPanels h2{font-size:19px;letter-spacing:-.25px;margin-bottom:12px}
#settingsPanels h3{margin:14px 0 5px;font-size:16px}
#settingsPanels p{line-height:1.55}
.settingsLead{font-size:14px;color:#64748b;margin:18px 0 6px}
#settingsPanels .card>div+div{border-top:1px solid #e6edf6;margin-top:16px;padding-top:12px}
#settingsPanels #rgbLedControl{border:0;margin:0;padding:0}
#settingsPanels #settingsDisplayCard{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:16px 25px}
#settingsDisplayCard>h2,#settingsDisplayCard>div:last-child{grid-column:1/-1}
#settingsPanels #settingsDisplayCard>div{min-width:0;margin:0;padding:0;border:0}
#settingsPanels #settingsDisplayCard>div:last-child{padding-top:12px;border-top:1px solid #e6edf6}
#settingsDisplayCard h3{margin-top:0}
#settingsPanels input,#settingsPanels select,#settingsPanels button{max-width:100%;min-width:0}
#settingsPanels{min-width:0;overflow-wrap:anywhere}
#settingsPanels button:disabled{opacity:.55;cursor:not-allowed}
#settingsPanels output{display:block;color:#52637d;font-size:14px;line-height:1.5}
#settingsPanels #restartDevice{background:#e8effb;color:#1c468f;border:1px solid #91afe0}
#msg{padding:10px 14px;margin:12px 0 3px;color:#17416e;background:#e5efff;border:1px solid #c7d9f4;border-radius:9px;line-height:1.45;font-size:14px}
#msg:empty{display:none}
#settingsFirmware{color:#64748b;font-size:13px;margin:24px 0 0;text-align:center}
@media(max-width:620px){body{margin:15px auto;padding:0 12px 20px}#settingsPanels #settingsDisplayCard{grid-template-columns:1fr;gap:14px}#settingsPanels #settingsDisplayCard>div+div{padding-top:12px;border-top:1px solid #e6edf6}h1{font-size:26px}#settingsTabList{grid-template-columns:repeat(3,minmax(0,1fr));gap:5px}#settingsTabList button{padding:12px 3px;font-size:13px}#settingsPanels .card{padding:16px}}
</style>
<script>
(()=>{
  const definitions=[
    ['anzeige','Anzeige','Bildschirm, Beleuchtung, Status-LED und Touchscreen.'],
    ['waage','Waage','Gewichtsanzeige und Kalibrierung der Wägezelle.'],
    ['verbindung','Verbindung','WLAN, IP-Adresse und Zeitsynchronisation.'],
    ['filament','Filament','Lokaler Bestand, NFC und Kopplung mit Spulenwerk.'],
    ['system','System','Firmware aktualisieren und Versionsinformation.']
  ];
  const byId=id=>document.getElementById(id);
  const oldTools=byId('tools'),network=byId('net')?.closest('.card'),
        ota=byId('ota')?.closest('.card'),ntp=byId('ntp')?.closest('.card'),
        hx=byId('hxCalibration')?.closest('.card'),
        weight=byId('weightFormat'),timer=byId('displayTimer'),
        rotation=byId('displayRotation'),led=byId('rgbLedControl'),
        inventory=byId('inventorySettings'),msg=byId('msg');
  // Keep the original functional DOM nodes and event handlers. If an earlier
  // firmware fragment did not render, leave the original page accessible.
  if(![oldTools,network,ota,ntp,hx,weight,timer,rotation,led,inventory,msg].every(Boolean))return;
  const tabList=document.createElement('nav');tabList.id='settingsTabList';
  tabList.setAttribute('role','tablist');tabList.setAttribute('aria-label','Einstellungsbereiche');
  const panels=document.createElement('main');panels.id='settingsPanels';
  const tabs=new Map(),areas=new Map();
  for(const [key,title,description] of definitions){
    const t=document.createElement('button');t.type='button';t.id='tab-'+key;t.textContent=title;
    t.setAttribute('role','tab');t.setAttribute('aria-controls','panel-'+key);
    const p=document.createElement('div');p.id='panel-'+key;p.setAttribute('role','tabpanel');
    p.setAttribute('aria-labelledby',t.id);p.tabIndex=0;
    const lead=document.createElement('p');lead.className='settingsLead';lead.textContent=description;
    p.append(lead);tabList.append(t);panels.append(p);tabs.set(key,t);areas.set(key,p);
    t.onclick=()=>activate(key,false);
  }
  function card(title,...children){
    const section=document.createElement('section');section.className='card';
    const h=document.createElement('h2');h.textContent=title;
    section.append(h,...children);return section;
  }
  const restartBox=document.createElement('div');
  restartBox.innerHTML='<h3>Display neu starten</h3><p>Startet die Waage und damit das Display neu. Gespeicherte Einstellungen bleiben erhalten. Bitte laufende Wiegungen und Schreibvorgänge vorher abschließen.</p><button id="restartDevice" type="button">Waage neu starten</button><output id="restartResult" role="status" aria-live="polite"></output>';
  const restart=restartBox.querySelector('button'),restartResult=restartBox.querySelector('output');
  restart.onclick=async()=>{
    if(!confirm('Waage jetzt neu starten? Das Display übernimmt die gespeicherte Ausrichtung.'))return;
    restart.disabled=true;restartResult.textContent='Neustart wird angefordert …';
    try{
      const response=await fetch('/api/system/restart',{method:'POST',headers:{'X-Setup':'1'}});
      if(!response.ok){const raw=await response.text();let detail=raw;try{detail=JSON.parse(raw).error||raw;}catch{}throw Error(detail||('HTTP '+response.status));}
      restartResult.textContent='Waage startet neu. Warte auf die Verbindung …';
      let remaining=20;
      const check=async()=>{
        const controller=new AbortController(),timeout=setTimeout(()=>controller.abort(),2500);
        try{
          const r=await fetch('/api/status',{cache:'no-store',signal:controller.signal});
          if(!r.ok)throw Error();
          await r.json();location.reload();return;
        }catch{
          if(--remaining>0)setTimeout(check,2000);
          else{restartResult.textContent='Verbindung noch nicht verfügbar. Bitte Seite später neu laden.';restart.disabled=false;}
        }finally{clearTimeout(timeout);}
      };
      setTimeout(check,10000);
    }catch(e){restartResult.textContent='Neustart nicht möglich: '+e.message;restart.disabled=false;}
  };
  const display=card('Display',timer,rotation,restartBox);display.id='settingsDisplayCard';
  timer.querySelector('h3').textContent='Beleuchtung';
  areas.get('anzeige').append(display,oldTools,card('Status-LED',led));
  oldTools.querySelector('h2').textContent='Touchscreen';
  areas.get('waage').append(card('Gewichtsanzeige',weight),hx);
  areas.get('verbindung').append(network,ntp);
  areas.get('filament').append(inventory);
  areas.get('system').append(ota);
  const anchor=byId('internetStatus')||document.querySelector('h1');
  msg.setAttribute('role','status');msg.setAttribute('aria-live','polite');
  anchor.after(tabList,msg,panels);
  function activate(key,focus){
    if(!tabs.has(key))key='anzeige';
    for(const [id,t] of tabs){
      const on=id===key;t.setAttribute('aria-selected',String(on));t.tabIndex=on?0:-1;
      areas.get(id).hidden=!on;
    }
    try{history.replaceState(null,'','#'+key);}catch{}
    if(focus)tabs.get(key).focus();
  }
  tabList.addEventListener('keydown',e=>{
    const ids=[...tabs.keys()],index=ids.indexOf(document.activeElement.id.replace('tab-',''));
    if(index<0)return;let next=index;
    if(e.key==='ArrowRight')next=(index+1)%ids.length;
    else if(e.key==='ArrowLeft')next=(index+ids.length-1)%ids.length;
    else if(e.key==='Home')next=0;
    else if(e.key==='End')next=ids.length-1;
    else return;
    e.preventDefault();activate(ids[next],true);
  });
  window.addEventListener('hashchange',()=>activate(location.hash.slice(1),false));
  activate(location.hash.slice(1),false);
})();
</script>)HTML";
