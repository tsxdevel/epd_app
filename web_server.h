#pragma once
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>

// Depends on globals from epd_app.ino:
//   events[], eventCount, _jokeSetup, _jokeDelivery,
//   g_refreshRequested, g_lastRefreshMs
// Depends on: cfg, saveDisplayMode, saveWeatherLocation (storage.h)
// Depends on: PHOTO_BYTES, PHOTO_FILE, MODE_* (config.h)

// ── Internal instances ────────────────────────────────────────────────────────
WebServer _webServer(80);
DNSServer _dnsServer;
static File _uploadFile;

// ── Config form (AP portal + WiFi settings page) ──────────────────────────────
static const char CONFIG_HTML[] =
  "<!DOCTYPE html><html><head>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>ESP Setup</title><style>"
  "body{font-family:sans-serif;max-width:420px;margin:40px auto;padding:0 16px}"
  "label{font-size:13px;color:#555;display:block;margin-top:10px}"
  "input{width:100%;padding:8px;margin-top:4px;box-sizing:border-box;"
         "font-size:16px;border:1px solid #ccc;border-radius:4px}"
  ".btn{margin-top:20px;width:100%;padding:12px;background:#08f;color:#fff;"
        "border:none;font-size:16px;cursor:pointer;border-radius:4px}"
  ".btn.danger{background:#c33}"
  "</style></head><body>"
  "<h2>ESP Setup</h2>"
  "<form method='POST' action='/config'>"
  "<label>WiFi SSID</label>"
  "<input name='ssid' type='text' autocomplete='off' value='%SSID%'>"
  "<label>WiFi Password</label>"
  "<input name='pass' type='password' autocomplete='off'>"
  "<label>Events Server URL</label>"
  "<input name='url' type='url' value='%URL%'>"
  "<button class='btn'>Save &amp; Connect</button>"
  "</form>"
  "<form method='POST' action='/enter-ap'>"
  "<button class='btn danger'>Enter AP Mode</button>"
  "</form>"
  "</body></html>";

// ── Dashboard ─────────────────────────────────────────────────────────────────
static const char DASHBOARD_HTML[] =
  "<!DOCTYPE html><html><head>"
  "<meta charset='utf-8'>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>ESP Config</title><style>"
  "body{font-family:sans-serif;max-width:540px;margin:20px auto;padding:0 16px}"
  ".row{display:flex;gap:8px;flex-wrap:wrap;margin:12px 0;align-items:center}"
  ".btn{padding:10px 16px;font-size:14px;cursor:pointer;border:none;"
        "border-radius:4px;background:#eee;color:#333}"
  ".btn.p{background:#08f;color:#fff}"
  "select,input[type=text]{padding:8px;font-size:14px;border:1px solid #ccc;"
                           "border-radius:4px}"
  "#st{font-size:13px;color:#888;margin:0 0 10px}"
  "pre{background:#f5f5f5;padding:10px;border-radius:4px;font-size:12px;"
       "white-space:pre-wrap;overflow:auto}"
  ".sw{display:flex;align-items:center;gap:10px;cursor:pointer;font-size:14px}"
  ".sw input{display:none}"
  ".sl{flex-shrink:0;width:42px;height:24px;background:#ccc;border-radius:12px;"
       "position:relative;transition:.2s}"
  ".sl:before{content:'';position:absolute;width:20px;height:20px;background:#fff;"
              "border-radius:50%;top:2px;left:2px;transition:.2s}"
  "input:checked+.sl{background:#08f}"
  "input:checked+.sl:before{left:20px}"
  "#wxRow,#phRow,#trRow{display:none;margin:6px 0}"
  "#trRes{display:flex;flex-wrap:wrap;gap:4px;margin-top:4px}"
  "</style></head><body>"
  "<h2>ESP Config</h2>"
  "<p id='st'>Loading...</p>"

  // Mode selector
  "<div class='row'>"
  "<label style='font-size:14px'>Display Mode:</label>"
  "<select id='md' onchange='setMode(this.value)'>"
  "<option value='0'>Summary (auto)</option>"
  "<option value='1'>Joke of the Day</option>"
  "<option value='2'>Weather</option>"
  "<option value='3'>Photo Frame</option>"
  "<option value='4'>Calendar</option>"
  "<option value='5'>Transit</option>"
  "</select>"
  "</div>"

  // Weather location (shown when mode=2)
  "<div id='wxRow' class='row'>"
  "<input id='wxLoc' type='text' placeholder='City, e.g. Berlin' style='flex:1'>"
  "<button class='btn' onclick='setWxLoc()'>Set</button>"
  "</div>"

  // Photo link (shown when mode=3)
  "<div id='phRow'>"
  "<a href='/photo' style='font-size:14px'>Upload / change photo &rarr;</a>"
  "</div>"

  // Transit stop search (shown when mode=5)
  "<div id='trRow'>"
  "<div class='row'>"
  "<input id='trQ' type='text' placeholder='Search stop, e.g. Dortmund Hbf' style='flex:1' oninput='searchSta()'>"
  "</div>"
  "<div id='trRes'></div>"
  "<p id='trCur' style='font-size:12px;color:#888;margin:4px 0 0'></p>"
  "</div>"

  // Actions
  "<div class='row'>"
  "<button class='btn p' onclick='act(\"/refresh\")'>Refresh Now</button>"
  "<button class='btn' onclick='location=\"/config\"'>WiFi Config</button>"
  "<button class='btn' onclick='act(\"/enter-ap\")'>AP Mode</button>"
  "<button class='btn' onclick='location=\"/app-config\"'>App Config</button>"
  "<label class='sw'>"
  "<input type='checkbox' id='fl' onchange='act(\"/invert\")'>"
  "<span class='sl'></span>Flip 180\u00b0"
  "</label>"
  "</div>"

  "<h3>This Week</h3><pre id='ev'>...</pre>"
  "<h3>Joke</h3><pre id='jk'>...</pre>"

  "<script>"
  "function act(u){fetch(u,{method:'POST'}).then(()=>setTimeout(load,600))}"
  "function setMode(v){"
  " fetch('/mode',{method:'POST',body:'value='+v,"
  "  headers:{'Content-Type':'application/x-www-form-urlencoded'}})"
  "  .then(()=>{showModeUI(parseInt(v));setTimeout(load,600)});"
  "}"
  "function showModeUI(m){"
  " document.getElementById('wxRow').style.display=m===2?'flex':'none';"
  " document.getElementById('phRow').style.display=m===3?'block':'none';"
  " document.getElementById('trRow').style.display=m===5?'block':'none';"
  "}"
  "var _staT;"
  "function searchSta(){"
  " clearTimeout(_staT);"
  " _staT=setTimeout(function(){"
  "  var q=document.getElementById('trQ').value.trim();"
  "  if(q.length<2)return;"
  "  fetch('/search-stop?q='+encodeURIComponent(q))"
  "   .then(function(r){"
  "    if(!r.ok)throw new Error('API error '+r.status+' \u2014 try again');"
  "    return r.json();"
  "   })"
  "   .then(function(d){"
  "    var h='';"
  "    d.forEach(function(s){"
  "     h+='<button class=\"btn\" onclick=\"pickSta(this)\" data-id=\"'+s.id+'\" data-nm=\"'+s.name+'\" style=\"font-size:12px;padding:4px 8px\">'+s.name+'</button>';"
  "    });"
  "    document.getElementById('trRes').innerHTML=h||'<small>No stops found</small>';"
  "   }).catch(function(e){document.getElementById('trRes').innerHTML='<small>'+(e.message||'Search failed')+'</small>';});"
  " },400);"
  "}"
  "function pickSta(el){"
  " var id=el.getAttribute('data-id'),name=el.getAttribute('data-nm');"
  " fetch('/transit-stop',{method:'POST',"
  "  body:'id='+encodeURIComponent(id)+'&name='+encodeURIComponent(name),"
  "  headers:{'Content-Type':'application/x-www-form-urlencoded'}})"
  "  .then(function(){"
  "   document.getElementById('trCur').textContent='Station: '+name;"
  "   document.getElementById('trRes').innerHTML='';"
  "   document.getElementById('trQ').value='';"
  "   setTimeout(load,600);"
  "  });"
  "}"
  "function setWxLoc(){"
  " const v=document.getElementById('wxLoc').value.trim();"
  " if(!v)return;"
  " fetch('/weather-loc',{method:'POST',body:'loc='+encodeURIComponent(v),"
  "  headers:{'Content-Type':'application/x-www-form-urlencoded'}})"
  "  .then(()=>setTimeout(load,600));"
  "}"
  "function load(){"
  " fetch('/status').then(r=>r.json()).then(d=>{"
  "  const ago=Math.floor((d.uptime-d.last_refresh)/1000);"
  "  document.getElementById('st').textContent="
  "   'IP: '+d.ip+' \u00b7 '+d.ssid+' \u00b7 uptime '+Math.floor(d.uptime/60000)+"
  "   'm \u00b7 refreshed '+(ago<60?ago+'s':Math.floor(ago/60)+'m')+' ago';"
  "  document.getElementById('md').value=d.mode||0;"
  "  showModeUI(parseInt(d.mode||0));"
  "  if(d.weather_loc)document.getElementById('wxLoc').value=d.weather_loc;"
  "  if(d.transit_stop_name)document.getElementById('trCur').textContent='Station: '+d.transit_stop_name;"
  "  document.getElementById('fl').checked=(d.rotation!==1);"
  " }).catch(()=>{});"
  " fetch('/events').then(r=>r.json()).then(d=>{"
  "  document.getElementById('ev').textContent="
  "   d.length?d.map(e=>e.start.slice(0,16)+' '+e.subject).join('\\n'):'(none)';"
  " }).catch(()=>{});"
  " fetch('/joke').then(r=>r.json()).then(d=>{"
  "  document.getElementById('jk').textContent="
  "   d.setup+(d.delivery?'\\n\u2014 '+d.delivery:'');"
  " }).catch(()=>{});"
  "}load();"
  "</script></body></html>";

// ── Photo upload/crop page ────────────────────────────────────────────────────
// Served at GET /photo. Canvas resizes image to 221×128, applies Floyd-Steinberg
// dithering to 3-colour palette (white/black/red), packs to 2 bits/pixel (7072 bytes),
// and POSTs as multipart to /upload-photo.
static const char PHOTO_HTML[] =
  "<!DOCTYPE html><html><head>"
  "<meta charset='utf-8'>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>Photo Upload</title><style>"
  "body{font-family:sans-serif;max-width:500px;margin:20px auto;padding:0 16px}"
  "canvas{border:1px solid #aaa;display:block;margin:10px 0;cursor:grab;"
          "image-rendering:pixelated;touch-action:none}"
  ".btn{padding:10px 18px;font-size:14px;cursor:pointer;border:none;"
        "border-radius:4px;background:#08f;color:#fff;margin:4px 2px}"
  ".sec{background:#08f;color:#fff}"
  "p.note{font-size:12px;color:#888}"
  "#msg{font-size:14px;margin-top:8px}"
  "</style></head><body>"
  "<h2>Photo Frame</h2>"
  "<p>Choose an image, drag to reposition, then upload.<br>"
  "<small>Canvas = right pane (221\u00d7128 px, 3-colour dithered).</small></p>"
  "<input type='file' id='fi' accept='image/*' onchange='loadImg(this)'>"
  "<div id='prev' style='display:none'>"
  "<canvas id='c' width='221' height='128' style='width:442px;height:256px'></canvas>"
  "<p class='note'>Drag to pan. Preview is 2\u00d7 zoom.</p>"
  "<button class='btn sec' onclick='showDither()'>Preview dithered</button>"
  "<button class='btn' onclick='upload()'>Upload to Display</button>"
  "<p id='msg'></p>"
  "</div>"
  "<p><a href='/'>← Dashboard</a></p>"
  "<script>"
  "const W=221,H=128;"
  "let src,offX=0,offY=0,drag=false,ds,dithered=null;"
  "const cv=document.getElementById('c'),ctx=cv.getContext('2d');"

  // Load image from file input
  "function loadImg(inp){"
  " const f=inp.files[0];if(!f)return;"
  " const img=new Image();"
  " img.onload=()=>{src=img;offX=offY=0;dithered=null;"
  "  document.getElementById('prev').style.display='block';renderRaw();};"
  " img.src=URL.createObjectURL(f);"
  "}"

  // Draw raw (non-dithered) crop preview
  "function renderRaw(){"
  " if(!src)return;"
  " ctx.fillStyle='#fff';ctx.fillRect(0,0,W,H);"
  " const sc=Math.max(W/src.width,H/src.height);"
  " const sw=src.width*sc,sh=src.height*sc;"
  " ctx.drawImage(src,(W-sw)/2+offX,(H-sh)/2+offY,sw,sh);"
  " dithered=null;"
  "}"

  // Drag to pan
  "function evXY(e){return e.touches?{x:e.touches[0].clientX/2,y:e.touches[0].clientY/2}:{x:e.offsetX/2,y:e.offsetY/2};}"
  "cv.addEventListener('mousedown',e=>{drag=true;const p=evXY(e);ds={x:p.x,y:p.y,ox:offX,oy:offY};});"
  "cv.addEventListener('mousemove',e=>{if(!drag)return;const p=evXY(e);offX=ds.ox+(p.x-ds.x);offY=ds.oy+(p.y-ds.y);renderRaw();});"
  "cv.addEventListener('mouseup',()=>drag=false);"
  "cv.addEventListener('touchstart',e=>{e.preventDefault();drag=true;const p=evXY(e);ds={x:p.x,y:p.y,ox:offX,oy:offY};},{passive:false});"
  "cv.addEventListener('touchmove',e=>{e.preventDefault();if(!drag)return;const p=evXY(e);offX=ds.ox+(p.x-ds.x);offY=ds.oy+(p.y-ds.y);renderRaw();},{passive:false});"
  "cv.addEventListener('touchend',()=>drag=false);"

  // Floyd-Steinberg dithering to 3-colour EPD palette
  "function ditherCanvas(){"
  " const id=ctx.getImageData(0,0,W,H);"
  " const r=new Float32Array(W*H),g=new Float32Array(W*H),b=new Float32Array(W*H);"
  " for(let i=0;i<W*H;i++){r[i]=id.data[i*4];g[i]=id.data[i*4+1];b[i]=id.data[i*4+2];}"
  " const pal=[[255,255,255],[0,0,0],[255,0,0]];"
  " const out=new Uint8Array(W*H);"
  " for(let y=0;y<H;y++){for(let x=0;x<W;x++){"
  "  const i=y*W+x;"
  "  const pr=Math.max(0,Math.min(255,r[i])),pg=Math.max(0,Math.min(255,g[i])),pb=Math.max(0,Math.min(255,b[i]));"
  "  let best=0,bd=1e9;"
  "  for(let c=0;c<3;c++){const dr=pr-pal[c][0],dg=pg-pal[c][1],db=pb-pal[c][2];const d=dr*dr+dg*dg+db*db;if(d<bd){bd=d;best=c;}}"
  "  out[i]=best;"
  "  const er=pr-pal[best][0],eg=pg-pal[best][1],eb=pb-pal[best][2];"
  "  if(x+1<W){r[i+1]+=er*7/16;g[i+1]+=eg*7/16;b[i+1]+=eb*7/16;}"
  "  if(y+1<H){"
  "   if(x>0){r[i+W-1]+=er*3/16;g[i+W-1]+=eg*3/16;b[i+W-1]+=eb*3/16;}"
  "   r[i+W]+=er*5/16;g[i+W]+=eg*5/16;b[i+W]+=eb*5/16;"
  "   if(x+1<W){r[i+W+1]+=er/16;g[i+W+1]+=eg/16;b[i+W+1]+=eb/16;}"
  "  }"
  " }}"
  " return out;"
  "}"

  // Pack dithered result: 2 bits/pixel (00=white,01=black,10=red), 7072 bytes
  "function packBits(d){"
  " const bytes=new Uint8Array(Math.ceil(W*H/4));"
  " for(let i=0;i<W*H;i++){const by=i>>2,sh=6-((i&3)<<1);bytes[by]|=(d[i]&3)<<sh;}"
  " return bytes;"
  "}"

  // Draw dithered preview onto canvas
  "function showDither(){"
  " if(!src)return;"
  " renderRaw();"
  " dithered=ditherCanvas();"
  " const id=ctx.createImageData(W,H);"
  " const pal=[[255,255,255],[0,0,0],[255,0,0]];"
  " for(let i=0;i<W*H;i++){"
  "  const c=pal[dithered[i]];"
  "  id.data[i*4]=c[0];id.data[i*4+1]=c[1];id.data[i*4+2]=c[2];id.data[i*4+3]=255;"
  " }"
  " ctx.putImageData(id,0,0);"
  "}"

  // Upload packed binary to ESP
  "function upload(){"
  " if(!src){return;}"
  " const msg=document.getElementById('msg');"
  " msg.textContent='Processing...';"
  " renderRaw();"
  " const d=ditherCanvas();"
  " const packed=packBits(d);"
  " const fd=new FormData();"
  " fd.append('file',new Blob([packed],{type:'application/octet-stream'}),'photo.bin');"
  " fetch('/upload-photo',{method:'POST',body:fd})"
  "  .then(r=>r.text()).then(t=>msg.textContent=t)"
  "  .catch(e=>msg.textContent='Upload failed: '+e);"
  "}"
  "</script></body></html>";

// ── App config page ───────────────────────────────────────────────────────────
static const char APP_CONFIG_HTML[] =
  "<!DOCTYPE html><html><head>"
  "<meta charset='utf-8'>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>App Config</title><style>"
  "body{font-family:sans-serif;max-width:420px;margin:20px auto;padding:0 16px}"
  "h3{margin:20px 0 6px;font-size:15px}"
  "label.field{font-size:13px;color:#555;display:block;margin-top:14px}"
  "input[type=number]{width:90px;padding:8px;font-size:16px;border:1px solid #ccc;"
                     "border-radius:4px}"
  ".sw{display:flex;align-items:center;gap:10px;cursor:pointer;font-size:14px;margin-top:14px}"
  ".sw input{display:none}"
  ".sl{flex-shrink:0;width:42px;height:24px;background:#ccc;border-radius:12px;"
       "position:relative;transition:.2s}"
  ".sl:before{content:'';position:absolute;width:20px;height:20px;background:#fff;"
              "border-radius:50%;top:2px;left:2px;transition:.2s}"
  "input:checked+.sl{background:#08f}"
  "input:checked+.sl:before{left:20px}"
  "#screens{margin-top:8px;padding:10px 14px;background:#f5f5f5;border-radius:6px;display:none}"
  "#screens label{display:flex;align-items:center;gap:8px;margin:7px 0;"
                 "font-size:14px;color:#333;cursor:pointer}"
  "#screens input[type=checkbox]{width:16px;height:16px;cursor:pointer}"
  ".btn{margin-top:20px;width:100%;padding:12px;background:#08f;color:#fff;"
        "border:none;font-size:16px;cursor:pointer;border-radius:4px}"
  "#msg{font-size:14px;margin-top:10px;color:#08f}"
  "</style></head><body>"
  "<h2>App Config</h2>"

  "<label class='field'>Refresh interval (minutes)</label>"
  "<input type='number' id='refMin' min='1' max='1440' value='30'>"

  "<label class='sw'>"
  "<input type='checkbox' id='cycEn' onchange='toggleCyc()'>"
  "<span class='sl'></span>Cycle screens"
  "</label>"

  "<div id='screens'>"
  "<div style='font-size:13px;color:#555;margin-bottom:4px'>Screens to include:</div>"
  "<label><input type='checkbox' value='0'> Summary (auto)</label>"
  "<label><input type='checkbox' value='1'> Joke of the Day</label>"
  "<label><input type='checkbox' value='2'> Weather</label>"
  "<label><input type='checkbox' value='3'> Photo Frame</label>"
  "<label><input type='checkbox' value='4'> Calendar</label>"
  "<label><input type='checkbox' value='5'> Transit</label>"
  "</div>"

  "<button class='btn' onclick='save()'>Save</button>"
  "<p id='msg'></p>"
  "<p><a href='/'>&#8592; Dashboard</a></p>"

  "<script>"
  "function toggleCyc(){"
  " document.getElementById('screens').style.display="
  "  document.getElementById('cycEn').checked?'block':'none';"
  "}"
  "function getMask(){"
  " var m=0;"
  " document.querySelectorAll('#screens input[type=checkbox]').forEach(function(cb){"
  "  if(cb.checked)m|=(1<<parseInt(cb.value));"
  " });"
  " return m;"
  "}"
  "function setMask(m){"
  " document.querySelectorAll('#screens input[type=checkbox]').forEach(function(cb){"
  "  cb.checked=!!(m&(1<<parseInt(cb.value)));"
  " });"
  "}"
  "function save(){"
  " var r=parseInt(document.getElementById('refMin').value)||30;"
  " if(r<1)r=1;if(r>1440)r=1440;"
  " var c=document.getElementById('cycEn').checked?1:0;"
  " var m=getMask();"
  " fetch('/save-app-config',{method:'POST',"
  "  body:'refresh_min='+r+'&cycle='+c+'&cycle_mask='+m,"
  "  headers:{'Content-Type':'application/x-www-form-urlencoded'}})"
  "  .then(function(){"
  "   var msg=document.getElementById('msg');"
  "   msg.textContent='Saved.';"
  "   setTimeout(function(){msg.textContent='';},2000);"
  "  });"
  "}"
  "fetch('/status').then(function(r){return r.json()}).then(function(d){"
  " if(d.refresh_min)document.getElementById('refMin').value=d.refresh_min;"
  " if(d.cycle_enabled){document.getElementById('cycEn').checked=true;toggleCyc();}"
  " if(d.cycle_mask)setMask(d.cycle_mask);"
  "}).catch(function(){});"
  "</script></body></html>";

// ── Internal handlers ─────────────────────────────────────────────────────────

void _serveConfigForm() {
  String page(CONFIG_HTML);
  page.replace("%SSID%", cfg.wifi_ssid);
  page.replace("%URL%",  cfg.events_url);
  _webServer.send(200, "text/html", page);
}

void _handleConfigPost() {
  String ssid = _webServer.arg("ssid");
  String pass = _webServer.arg("pass");
  String url  = _webServer.arg("url");
  if (ssid.isEmpty()) { _webServer.send(400, "text/plain", "SSID required"); return; }
  if (url.isEmpty())  url = cfg.events_url;
  saveWiFiConfig(ssid.c_str(), pass.c_str(), url.c_str());
  _webServer.send(200, "text/html",
    "<html><body><p>Saved. Restarting in 2 seconds...</p></body></html>");
  delay(2000);
  ESP.restart();
}

void _handleDashboard() {
  _webServer.send(200, "text/html", DASHBOARD_HTML);
}

void _handlePhotoPage() {
  _webServer.send(200, "text/html", PHOTO_HTML);
}

void _handleRefresh() {
  g_refreshRequested = true;
  _webServer.sendHeader("Location", "/");
  _webServer.send(303);
}

void _handleInvert() {
  cfg.rotation = (cfg.rotation == 1) ? 3 : 1;
  saveRotation(cfg.rotation);
  display.setRotation(cfg.rotation);
  g_refreshRequested = true;
  _webServer.sendHeader("Location", "/");
  _webServer.send(303);
}

void _handleSetMode() {
  String v = _webServer.arg("value");
  if (v.length()) {
    uint8_t m = (uint8_t)v.toInt();
    if (m <= MODE_TRANSIT) {
      saveDisplayMode(m);
      g_refreshRequested = true;
    }
  }
  _webServer.send(200, "text/plain", "OK");
}

void _handleSetWeatherLoc() {
  String loc = _webServer.arg("loc");
  if (loc.length()) {
    saveWeatherLocation(loc.c_str());
    g_refreshRequested = true;
  }
  _webServer.send(200, "text/plain", "OK");
}

// Photo upload: multipart file handler
void _handlePhotoUpload() {
  HTTPUpload& up = _webServer.upload();
  if (up.status == UPLOAD_FILE_START) {
    Serial.printf("Photo upload start: %s\n", up.filename.c_str());
    _uploadFile = LittleFS.open(PHOTO_FILE, "w");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (_uploadFile) _uploadFile.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    if (_uploadFile) {
      _uploadFile.close();
      Serial.printf("Photo upload complete: %d bytes\n", (int)up.totalSize);
    }
  }
}

void _handleEvents() {
  DynamicJsonDocument doc(4096);
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < eventCount; i++) {
    JsonObject obj = arr.createNestedObject();
    obj["subject"] = events[i].subject;
    char buf[18];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
             events[i].startYear, events[i].startMonth, events[i].startDay,
             events[i].startHour, events[i].startMin);
    obj["start"] = buf;
  }
  String out;
  serializeJson(doc, out);
  _webServer.send(200, "application/json", out);
}

void _handleJoke() {
  StaticJsonDocument<512> doc;
  doc["setup"]    = _jokeSetup;
  doc["delivery"] = _jokeDelivery;
  String out;
  serializeJson(doc, out);
  _webServer.send(200, "application/json", out);
}

void _handleSearchStop() {
  String q = _webServer.arg("q");
  if (q.length() < 2) { _webServer.send(200, "application/json", "[]"); return; }

  // URL-encode query for upstream request
  String enc;
  for (int i = 0; i < (int)q.length(); i++) {
    char c = q[i];
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
      enc += c;
    } else {
      char buf[4];
      snprintf(buf, sizeof(buf), "%%%02X", (uint8_t)c);
      enc += buf;
    }
  }

  String url = String("https://v6.db.transport.rest/locations?query=") + enc + "&results=6";

  String body;
  int code = -1;
  for (int attempt = 0; attempt < 2; attempt++) {
    if (attempt > 0) delay(3000);
    WiFiClientSecure wc;
    wc.setInsecure();
    wc.setTimeout(15);
    HTTPClient http;
    http.setTimeout(15000);
    http.begin(wc, url);
    code = http.GET();
    if (code == 200) {
      body = http.getString();
      http.end();
      break;
    }
    Serial.printf("Stop search HTTP %d%s\n", code, attempt == 0 ? ", retrying..." : "");
    http.end();
  }
  if (code != 200) {
    // Forward the upstream status so the browser can show a meaningful error
    _webServer.send(code > 0 ? code : 503, "application/json", "[]");
    return;
  }
  Serial.printf("Stop search: %d bytes\n", body.length());

  StaticJsonDocument<96> filter;
  filter[0]["id"]   = true;
  filter[0]["name"] = true;
  filter[0]["type"] = true;

  DynamicJsonDocument doc(1024);
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter)) || !doc.is<JsonArray>()) {
    _webServer.send(200, "application/json", "[]");
    return;
  }

  // Build output JSON using ArduinoJson for safe string escaping
  String out = "[";
  bool first = true;
  for (JsonObject loc : doc.as<JsonArray>()) {
    const char* type = loc["type"] | "";
    if (strcmp(type, "stop") != 0 && strcmp(type, "station") != 0) continue;
    if (!first) out += ",";
    first = false;
    StaticJsonDocument<256> item;
    item["id"]   = loc["id"]   | "";
    item["name"] = loc["name"] | "";
    String s;
    serializeJson(item, s);
    out += s;
  }
  out += "]";
  _webServer.send(200, "application/json", out);
}

static bool _validStopId(const String& id) {
  if (id.length() == 0 || id.length() > 23) return false;
  for (int i = 0; i < (int)id.length(); i++)
    if (!isAlphaNumeric(id[i]) && id[i] != '-' && id[i] != '_') return false;
  return true;
}

void _handleAppConfigPage() {
  _webServer.send(200, "text/html", APP_CONFIG_HTML);
}

void _handleSaveAppConfig() {
  String refStr  = _webServer.arg("refresh_min");
  String cycStr  = _webServer.arg("cycle");
  String maskStr = _webServer.arg("cycle_mask");

  uint16_t refresh_min   = refStr.length()
    ? (uint16_t)constrain((int)refStr.toInt(), 1, 1440)
    : cfg.refresh_min;
  uint8_t cycle_enabled  = cycStr.length()  ? (uint8_t)(cycStr.toInt() ? 1 : 0) : cfg.cycle_enabled;
  uint8_t cycle_mask     = maskStr.length() ? (uint8_t)maskStr.toInt() : cfg.cycle_mask;

  saveAppConfig(refresh_min, cycle_enabled, cycle_mask);
  g_cycleCurrentMode = -1;   // reset cycle position on config change
  _webServer.send(200, "text/plain", "OK");
}

void _handleSetTransitStop() {
  String id   = _webServer.arg("id");
  String name = _webServer.arg("name");
  if (_validStopId(id) && name.length()) {
    saveTransitStop(id.c_str(), name.c_str());
    g_refreshRequested = true;
  }
  _webServer.send(200, "text/plain", "OK");
}

void _handleStatus() {
  StaticJsonDocument<512> doc;
  doc["ip"]           = WiFi.localIP().toString();
  doc["ssid"]         = cfg.wifi_ssid;
  doc["uptime"]       = (uint32_t)millis();
  doc["last_refresh"] = (uint32_t)g_lastRefreshMs;
  doc["rotation"]     = cfg.rotation;
  doc["mode"]         = cfg.display_mode;
  doc["weather_loc"]       = cfg.weather_loc;
  doc["transit_stop_name"] = cfg.transit_stop_name;
  doc["refresh_min"]       = cfg.refresh_min;
  doc["cycle_enabled"]     = cfg.cycle_enabled;
  doc["cycle_mask"]        = cfg.cycle_mask;
  String out;
  serializeJson(doc, out);
  _webServer.send(200, "application/json", out);
}

// ── Public API ────────────────────────────────────────────────────────────────

void startAPMode();  // forward declaration — defined below

void _handleEnterAP() {
  _webServer.send(200, "text/html",
    "<!DOCTYPE html><html><head>"
    "<meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>AP Mode</title>"
    "<style>body{font-family:sans-serif;max-width:420px;margin:40px auto;padding:0 16px}</style>"
    "</head><body>"
    "<h2>Entering AP mode&hellip;</h2>"
    "<p>The display will show setup instructions.</p>"
    "<p>Connect to Wi-Fi network <strong>ESP AP</strong> (no password),<br>"
    "then open <a href='http://192.168.4.1'>192.168.4.1</a> in your browser.</p>"
    "</body></html>");
  delay(500);  // let TCP flush before blocking
  startAPMode();
}

void startAPMode() {
  Serial.println("Starting AP mode: 'ESP AP'");
  drawAPPrompt();

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID);
  Serial.printf("AP IP: %s\n", WiFi.softAPIP().toString().c_str());

  _dnsServer.start(53, "*", WiFi.softAPIP());

  _webServer.on("/",       HTTP_GET,  _serveConfigForm);
  _webServer.on("/config", HTTP_GET,  _serveConfigForm);
  _webServer.on("/config", HTTP_POST, _handleConfigPost);
  _webServer.onNotFound(_serveConfigForm);
  _webServer.begin();

  Serial.println("Connect to 'ESP AP', open 192.168.4.1");
  while (true) {
    _dnsServer.processNextRequest();
    _webServer.handleClient();
    yield();
  }
}

void startWebServer() {
  _webServer.on("/",              HTTP_GET,  _handleDashboard);
  _webServer.on("/photo",         HTTP_GET,  _handlePhotoPage);
  _webServer.on("/refresh",       HTTP_POST, _handleRefresh);
  _webServer.on("/invert",        HTTP_POST, _handleInvert);
  _webServer.on("/mode",          HTTP_POST, _handleSetMode);
  _webServer.on("/weather-loc",   HTTP_POST, _handleSetWeatherLoc);
  _webServer.on("/upload-photo",  HTTP_POST,
    []() {
      _webServer.send(200, "text/plain",
        _uploadFile ? "Photo uploaded. Switching to Photo mode." : "Upload failed.");
      if (_uploadFile) {
        saveDisplayMode(MODE_PHOTO);
        g_refreshRequested = true;
      }
    },
    _handlePhotoUpload);
  _webServer.on("/app-config",      HTTP_GET,  _handleAppConfigPage);
  _webServer.on("/save-app-config", HTTP_POST, _handleSaveAppConfig);
  _webServer.on("/search-stop",     HTTP_GET,  _handleSearchStop);
  _webServer.on("/transit-stop",  HTTP_POST, _handleSetTransitStop);
  _webServer.on("/events",        HTTP_GET,  _handleEvents);
  _webServer.on("/joke",          HTTP_GET,  _handleJoke);
  _webServer.on("/status",        HTTP_GET,  _handleStatus);
  _webServer.on("/config",        HTTP_GET,  _serveConfigForm);
  _webServer.on("/config",        HTTP_POST, _handleConfigPost);
  _webServer.on("/enter-ap",      HTTP_POST, _handleEnterAP);
  _webServer.begin();
  Serial.println("Web server started.");
}

void handleClient() {
  _webServer.handleClient();
}
