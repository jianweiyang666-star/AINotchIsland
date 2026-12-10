#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <esp_system.h>
#include <time.h>
#include "config.h"
#include "state.h"

struct SavedWifi {
  String ssid;
  String pass;
};

static const char kWebIndexHtml[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>AI 灵动岛 · 控制台</title>
<style>
  :root{--bg:#0b0c10;--card:#151821;--border:#262b38;--text:#f3f5f8;--muted:#8d96a8;--accent:#4da3ff;--green:#35de8f;--amber:#fcc23d;--red:#ff5c61;}
  *{box-sizing:border-box;margin:0;padding:0}
  body{font-family:-apple-system,BlinkMacSystemFont,"PingFang SC","Helvetica Neue",sans-serif;background:var(--bg);color:var(--text);padding:16px;max-width:460px;margin:0 auto;line-height:1.5}
  h1{font-size:20px;font-weight:700;display:flex;align-items:center;gap:8px;margin-bottom:4px}
  .sub{font-size:12px;color:var(--muted);margin-bottom:14px}
  .card{background:var(--card);border:1px solid var(--border);border-radius:16px;padding:14px;margin-bottom:12px}
  .title{font-size:14px;font-weight:600;margin-bottom:10px;display:flex;justify-content:space-between;align-items:center}
  .pill{font-size:11px;padding:3px 9px;border-radius:999px;background:#1f2533;color:var(--muted)}
  .pill.ok{background:rgba(53,222,143,.16);color:var(--green)}
  .pill.ap{background:rgba(77,163,255,.16);color:var(--accent)}
  .row{display:flex;gap:8px;align-items:center;margin-bottom:8px}
  input,select{width:100%;padding:10px 12px;border-radius:10px;border:1px solid var(--border);background:#0f1219;color:var(--text);font-size:14px;outline:none}
  input:focus{border-color:var(--accent)}
  button{padding:10px 14px;border-radius:10px;border:none;background:var(--accent);color:#fff;font-weight:600;font-size:13px;cursor:pointer;white-space:nowrap}
  button.sec{background:#232938;color:var(--text)}
  button.del{background:rgba(255,92,97,.18);color:var(--red);padding:6px 10px;font-size:12px}
  button:active{opacity:.8}
  .grid{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
  .grid4{display:grid;grid-template-columns:repeat(4,1fr);gap:6px}
  .chip{padding:9px 6px;border-radius:10px;background:#1d2230;border:1px solid transparent;color:var(--text);font-size:12px;text-align:center;cursor:pointer}
  .chip.active{border-color:var(--accent);background:rgba(77,163,255,.18);font-weight:600}
  .list-item{display:flex;justify-content:space-between;align-items:center;padding:8px 10px;background:#0f1219;border-radius:10px;margin-bottom:6px;font-size:13px}
  .scan-list{max-height:170px;overflow-y:auto;margin-bottom:10px}
  .scan-item{display:flex;justify-content:space-between;padding:8px 10px;border-radius:8px;cursor:pointer;font-size:13px;border-bottom:1px solid #1a1f2c}
  .scan-item:hover{background:#1c2231}
  .toast{position:fixed;bottom:20px;left:50%;transform:translateX(-50%);background:#232938;border:1px solid var(--border);padding:9px 16px;border-radius:999px;font-size:13px;display:none;z-index:99}
  input[type=range]{padding:0;height:6px;accent-color:var(--accent)}
</style>
</head>
<body>
  <h1>🏝️ AI 灵动岛 · 桌面副屏</h1>
  <div class="sub" id="statusLine">正在加载设备状态...</div>

  <div class="card">
    <div class="title">
      <span>WiFi 多网络配网（最多记住 5 个）</span>
      <span class="pill" id="netBadge">--</span>
    </div>
    <div class="row">
      <button class="sec" style="width:100%" onclick="scanWifi()">🔍 扫描附近 2.4GHz WiFi</button>
    </div>
    <div class="scan-list" id="scanList"></div>
    <div class="row"><input id="ssid" placeholder="输入或点击上方 WiFi 名称（仅支持 2.4GHz）"></div>
    <div class="row"><input id="pass" type="password" placeholder="WiFi 密码（无密码留空）"></div>
    <div class="row">
      <button style="width:100%" onclick="saveWifi()">保存并连接 WiFi</button>
    </div>
    <div style="font-size:12px;color:var(--muted);margin:10px 0 6px">已记忆 WiFi（换地方自动择优切换）：</div>
    <div id="savedList"></div>
  </div>

  <div class="card">
    <div class="title"><span>桌宠皮肤 & 动效预览</span><button class="sec" style="padding:5px 10px;font-size:12px" onclick="poke()">✨ 戳一下</button></div>
    <div class="grid" id="skinGrid"></div>
    <div style="height:8px"></div>
    <div class="grid4" id="moodGrid"></div>
  </div>

  <div class="card">
    <div class="title">
      <span>🔐 设备名 & 配对码保护</span>
      <span class="pill" id="pairBadge">--</span>
    </div>
    <div class="row"><input id="devName" maxlength="24" placeholder="自定义设备名（如 Desk-4.3 / AINotch-2ECC）"></div>
    <div class="row">
      <input id="pairInput" maxlength="8" placeholder="输入屏幕显示的 4 位配对码（用于验证/预览）" style="text-transform:uppercase">
      <button class="sec" onclick="saveDevice(false)">保存设备名</button>
    </div>
    <div class="row">
      <button class="sec" style="flex:1" id="pairLockBtn" onclick="togglePairLock()">配对码保护：开启</button>
      <button class="del" style="padding:10px 12px;font-size:13px" onclick="saveDevice(true)">🔄 换新配对码</button>
    </div>
    <div style="font-size:11px;color:var(--muted);margin-top:4px" id="deviceMetaLine">
      每块板子有独立域名和 4 位配对码（显示在板子屏幕上），仅已绑定的 Mac 可同步。
    </div>
  </div>

  <div class="card">
    <div class="title"><span>屏幕与外壳适配</span></div>
    <div class="row" style="justify-content:space-between;font-size:13px">
      <span>屏幕亮度：<b id="briVal">85%</b></span>
      <button class="sec" id="rotBtn" onclick="toggleRot()">屏幕方向：正向</button>
    </div>
    <input type="range" id="briSlider" min="25" max="255" value="215" oninput="onBriInput(this.value)" onchange="saveDisplay()">
    <div style="font-size:11px;color:var(--muted);margin-top:8px" id="hostHintLine">
      局域网固定地址：<b>http://ainotch.local</b>（Mac 端自动发现，无需手动填 IP）
    </div>
  </div>

  <div class="toast" id="toast"></div>
<script>
const SKINS=[
  {id:'minimalCat',name:'多多'},
  {id:'pixelPet',name:'银龙娘'},
  {id:'mochiGhost',name:'星狐娘'},
  {id:'appleAura',name:'焦糖妹'},
  {id:'deepseekWhale',name:'鲸鱼娘'},
  {id:'silverCoffee',name:'银咖君'}
];
const MOODS=[
  {id:'idle',name:'打盹'},
  {id:'working',name:'干活'},
  {id:'done',name:'完成'},
  {id:'attention',name:'提醒'}
];
let curState={skin:'silverCoffee',mood:'idle',brightness:215,rotate180:false,deviceId:'',deviceName:'',hostname:'ainotch.local',pairRequired:true,macName:''};

function getStoredPair(){
  const inp=document.getElementById('pairInput');
  const v=(inp?inp.value:'').trim().toUpperCase();
  if(v){try{localStorage.setItem('ainotch_pair_'+curState.deviceId,v);}catch(e){} return v;}
  try{return (localStorage.getItem('ainotch_pair_'+curState.deviceId)||'').trim().toUpperCase();}catch(e){return '';}
}

function toast(msg){
  const t=document.getElementById('toast');
  t.textContent=msg;t.style.display='block';
  clearTimeout(window._tt);
  window._tt=setTimeout(()=>t.style.display='none',2400);
}

function renderPickers(){
  document.getElementById('skinGrid').innerHTML=SKINS.map(s=>
    `<div class="chip ${curState.skin===s.id?'active':''}" onclick="setPreview('${s.id}',curState.mood)">${s.name}</div>`
  ).join('');
  document.getElementById('moodGrid').innerHTML=MOODS.map(m=>
    `<div class="chip ${curState.mood===m.id?'active':''}" onclick="setPreview(curState.skin,'${m.id}')">${m.name}</div>`
  ).join('');
  document.getElementById('briSlider').value=curState.brightness;
  document.getElementById('briVal').textContent=Math.round(curState.brightness*100/255)+'%';
  document.getElementById('rotBtn').textContent='屏幕方向：'+(curState.rotate180?'翻转180°':'正向');
  document.getElementById('pairLockBtn').textContent='配对码保护：'+(curState.pairRequired?'已开启':'已关闭');
  const pb=document.getElementById('pairBadge');
  pb.className='pill '+(curState.pairRequired?'ok':'');
  pb.textContent=curState.pairRequired?'需配对码':'开放模式';
}

async function loadStatus(){
  try{
    const r=await fetch('/api/status');
    const d=await r.json();
    curState.skin=d.skin; curState.mood=d.mood;
    curState.brightness=d.brightness; curState.rotate180=d.rotate180;
    curState.deviceId=d.deviceId||''; curState.deviceName=d.deviceName||'AINotch';
    curState.hostname=d.hostname||'ainotch.local'; curState.pairRequired=d.pairRequired!==false;
    curState.macName=d.macName||'';
    const dn=document.getElementById('devName');
    if(dn && document.activeElement!==dn) dn.value=curState.deviceName;
    const pi=document.getElementById('pairInput');
    if(pi && !pi.value && curState.deviceId){
      try{pi.value=localStorage.getItem('ainotch_pair_'+curState.deviceId)||'';}catch(e){}
    }
    const badge=document.getElementById('netBadge');
    if(d.netMode==='wifi'){
      badge.className='pill ok'; badge.textContent='WiFi 已连接';
      const macTxt=curState.macName?(' · 已连 '+curState.macName):'';
      document.getElementById('statusLine').textContent=`${curState.deviceName} · ${d.ssid} · ${d.ip} (${d.rssi} dBm)${macTxt}`;
    }else if(d.netMode==='portal'){
      badge.className='pill ap'; badge.textContent='热点配网中';
      document.getElementById('statusLine').textContent=`热点 ${d.apSsid||'AINotch-Setup'} · 请选择下方 WiFi 完成配网`;
    }else{
      badge.className='pill'; badge.textContent='连接中...';
      document.getElementById('statusLine').textContent='正在连接已保存的 WiFi...';
    }
    document.getElementById('hostHintLine').innerHTML=`局域网专属地址：<b>http://${curState.hostname}</b> · 设备 ID：<b>${curState.deviceId}</b>`;
    document.getElementById('deviceMetaLine').textContent=`当前绑定电脑：${curState.macName||'等待 Mac 输入屏幕配对码连接'}（配对码仅显示在设备实体屏幕上）`;
    const sl=document.getElementById('savedList');
    if(!d.savedWifis||d.savedWifis.length===0){
      sl.innerHTML='<div style="font-size:12px;color:var(--muted)">暂无已保存 WiFi</div>';
    }else{
      sl.innerHTML=d.savedWifis.map(w=>
        `<div class="list-item"><span>📶 ${w}</span><button class="del" onclick="delWifi('${w.replace(/'/g,"\\'")}')">删除</button></div>`
      ).join('');
    }
    renderPickers();
  }catch(e){}
}

async function scanWifi(){
  const box=document.getElementById('scanList');
  box.innerHTML='<div style="font-size:12px;color:var(--muted);padding:6px">正在扫描周围 2.4GHz WiFi...</div>';
  try{
    const r=await fetch('/api/wifi/scan');
    const list=await r.json();
    if(!list.length){box.innerHTML='<div style="font-size:12px;color:var(--muted);padding:6px">未扫到 2.4GHz 网络，请重试</div>';return;}
    box.innerHTML=list.map(n=>
      `<div class="scan-item" onclick="pickSsid('${n.ssid.replace(/'/g,"\\'")}')"><span>${n.ssid}</span><span style="color:var(--muted)">${n.rssi} dBm ${n.open?'开放':'🔒'}</span></div>`
    ).join('');
  }catch(e){box.innerHTML='<div style="font-size:12px;color:var(--red);padding:6px">扫描失败</div>';}
}

function pickSsid(s){
  document.getElementById('ssid').value=s;
  document.getElementById('pass').focus();
}

async function saveWifi(){
  const ssid=document.getElementById('ssid').value.trim();
  const pass=document.getElementById('pass').value;
  if(!ssid){toast('请先填写或选择 WiFi 名称');return;}
  toast('已保存，正在连接 '+ssid+' ...');
  try{
    await fetch('/api/wifi/add',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid,pass})});
    setTimeout(loadStatus,2500);
  }catch(e){}
}

async function delWifi(ssid){
  await fetch('/api/wifi/delete',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid})});
  toast('已删除 '+ssid);
  loadStatus();
}

async function setPreview(skin,mood){
  curState.skin=skin; curState.mood=mood; renderPickers();
  const counts=mood==='attention'?{red:1,yellow:0,green:0}:mood==='working'?{red:0,yellow:2,green:0}:mood==='done'?{red:0,yellow:0,green:2}:{red:0,yellow:0,green:0};
  const r=await fetch('/api/state',{method:'POST',headers:{'Content-Type':'application/json','X-AINotch-Pair':getStoredPair()},body:JSON.stringify({skin,mood,...counts,app:'Web Preview',pair:getStoredPair()})});
  if(r.status===401) toast('请先在下方填入板子屏幕显示的 4 位配对码');
}

async function poke(){
  const r=await fetch('/api/state',{method:'POST',headers:{'Content-Type':'application/json','X-AINotch-Pair':getStoredPair()},body:JSON.stringify({poke:Date.now()%100000,pair:getStoredPair()})});
  if(r.status===401) toast('请先填入屏幕显示的 4 位配对码');
  else toast('✨ 已触发互动动效');
}

async function saveDevice(regen){
  const name=document.getElementById('devName').value.trim();
  const pair=getStoredPair();
  const body={pair};
  if(name) body.deviceName=name;
  if(regen) body.regeneratePair=true;
  const r=await fetch('/api/device',{method:'POST',headers:{'Content-Type':'application/json','X-AINotch-Pair':pair},body:JSON.stringify(body)});
  const d=await r.json().catch(()=>({}));
  if(r.status===401){toast('配对码不对，请填入板子屏幕上显示的 4 位码');return;}
  if(regen && d.pairCode){
    document.getElementById('pairInput').value=d.pairCode;
    try{localStorage.setItem('ainotch_pair_'+curState.deviceId,d.pairCode);}catch(e){}
    toast('已生成新配对码：'+d.pairCode+'（旧 Mac 已解绑）');
  }else{
    toast('设备设置已保存');
  }
  loadStatus();
}

async function togglePairLock(){
  const next=!curState.pairRequired;
  const pair=getStoredPair();
  const r=await fetch('/api/device',{method:'POST',headers:{'Content-Type':'application/json','X-AINotch-Pair':pair},body:JSON.stringify({pair,pairRequired:next})});
  if(r.status===401){toast('请先输入当前 4 位配对码再修改');return;}
  curState.pairRequired=next;
  renderPickers();
  toast(next?'已开启配对码保护':'已关闭配对码保护（开放模式）');
  loadStatus();
}

function onBriInput(v){
  curState.brightness=parseInt(v,10);
  document.getElementById('briVal').textContent=Math.round(curState.brightness*100/255)+'%';
}

function toggleRot(){
  curState.rotate180=!curState.rotate180;
  renderPickers();
  saveDisplay();
}

async function saveDisplay(){
  await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({brightness:curState.brightness,rotate180:curState.rotate180,skin:curState.skin})});
  toast('显示设置已保存');
}

loadStatus();
</script>
</body>
</html>)rawliteral";

class WifiPortalManager {
public:
  void begin() {
    initDeviceIdentity();
    loadConfigFromNvs();
    setupHttpRoutes();
    // Kick off initial connection attempt
    if (savedWifis_.empty()) {
      startCaptivePortal();
    } else {
      startStationConnect();
    }
  }

  void loop() {
    if (apActive_) {
      dnsServer_.processNextRequest();
    }
    server_.handleClient();
    pollSerialBridge();

    IslandState snap = gState.snapshot();
    if (snap.forcePortalRequested) {
      gState.update([](IslandState& s) {
        s.forcePortalRequested = false;
        s.hidePortalOverlay = false;
      });
      startCaptivePortal();
      return;
    }

    if (snap.configDirty) {
      saveDisplayPrefs(snap.brightness, snap.rotate180, snap.skin);
      gState.update([](IslandState& s) { s.configDirty = false; });
    }

    if (pendingReconnect_) {
      pendingReconnect_ = false;
      startStationConnect();
      return;
    }

    uint32_t now = millis();
    if (connecting_) {
      wl_status_t st = WiFi.status();
      if (st == WL_CONNECTED) {
        onWifiConnected();
      } else if (now - connectStartMs_ > 12000UL) {
        Serial.println("[WiFi] Connect timed out, trying next saved network...");
        tryNextSavedWifi();
      }
    } else if (!apActive_) {
      // Connected mode: monitor health every 5s
      if (now - lastHealthCheckMs_ > 5000UL) {
        lastHealthCheckMs_ = now;
        if (WiFi.status() == WL_CONNECTED) {
          int8_t rssi = WiFi.RSSI();
          gState.update([rssi](IslandState& s) { s.rssi = rssi; });
        } else {
          Serial.println("[WiFi] Connection lost! Reconnecting...");
          gState.update([](IslandState& s) { s.netMode = NET_CONNECTING; });
          startStationConnect();
        }
      }
    } else {
      // In AP portal mode: if we have saved WiFis and nobody is connected to AP,
      // silently retry every 60s so router reboots self-heal automatically.
      if (!savedWifis_.empty() && WiFi.softAPgetStationNum() == 0 &&
          (now - lastApRetryMs_ > 60000UL)) {
        lastApRetryMs_ = now;
        Serial.println("[WiFi] Auto-retrying saved WiFis while AP is idle...");
        startStationConnect();
      }
    }
  }

  void saveDisplayPrefs(uint8_t brightness, bool rot180, SkinId skin) {
    prefs_.begin("ainotch", false);
    prefs_.putUChar("bri", brightness);
    prefs_.putBool("rot180", rot180);
    prefs_.putUChar("skin", (uint8_t)skin);
    prefs_.end();
  }

private:
  WebServer server_{80};
  DNSServer dnsServer_;
  Preferences prefs_;

  std::vector<SavedWifi> savedWifis_;
  std::vector<int> connectOrder_;
  size_t connectIdx_ = 0;

  bool apActive_ = false;
  bool connecting_ = false;
  bool pendingReconnect_ = false;
  bool mdnsStarted_ = false;
  bool hasLastRemoteSkin_ = false;
  SkinId lastRemoteSkin_ = SKIN_SILVER_COFFEE;
  uint32_t connectStartMs_ = 0;
  uint32_t lastHealthCheckMs_ = 0;
  uint32_t lastApRetryMs_ = 0;
  String serialLine_;

  String deviceId_;
  String deviceName_;
  String mdnsHost_;
  String apSsid_;
  String pairCode_;
  bool   pairRequired_ = true;

  void initDeviceIdentity() {
    uint8_t mac[6] = {};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char idBuf[8];
    snprintf(idBuf, sizeof(idBuf), "%02X%02X", mac[4], mac[5]);
    deviceId_ = String(idBuf);

    char hostBuf[28];
    snprintf(hostBuf, sizeof(hostBuf), "%s-%02x%02x", MDNS_HOSTNAME, mac[4], mac[5]);
    mdnsHost_ = String(hostBuf);

    char apBuf[28];
    snprintf(apBuf, sizeof(apBuf), "AINotch-%s", idBuf);
    apSsid_ = String(apBuf);

    deviceName_ = String("AINotch-") + deviceId_;
    pairCode_   = deviceId_; // Deterministic 4-char default PIN, regeneratable anytime
  }

  void syncIdentityToState() {
    gState.update([this](IslandState& s) {
      strncpy(s.deviceId,   deviceId_.c_str(),   sizeof(s.deviceId) - 1);
      strncpy(s.deviceName, deviceName_.c_str(), sizeof(s.deviceName) - 1);
      strncpy(s.mdnsHost,   mdnsHost_.c_str(),   sizeof(s.mdnsHost) - 1);
      strncpy(s.apSsid,     apSsid_.c_str(),     sizeof(s.apSsid) - 1);
      strncpy(s.pairCode,   pairCode_.c_str(),   sizeof(s.pairCode) - 1);
      s.deviceId[sizeof(s.deviceId) - 1]     = '\0';
      s.deviceName[sizeof(s.deviceName) - 1] = '\0';
      s.mdnsHost[sizeof(s.mdnsHost) - 1]     = '\0';
      s.apSsid[sizeof(s.apSsid) - 1]         = '\0';
      s.pairCode[sizeof(s.pairCode) - 1]     = '\0';
      s.pairRequired = pairRequired_;
    });
  }

  void persistDeviceIdentityToNvs() {
    prefs_.begin("ainotch", false);
    prefs_.putString("dev_name", deviceName_);
    prefs_.putString("pair_code", pairCode_);
    prefs_.putBool("pair_req", pairRequired_);
    prefs_.end();
    syncIdentityToState();
    if (mdnsStarted_) {
      startMdnsAdvert();
    }
  }

  String generateRandomPairCode() {
    // 4-digit unambiguous numeric PIN (1000..9999) — super fast to type on Mac
    uint32_t v = 1000 + (esp_random() % 9000);
    char buf[8];
    snprintf(buf, sizeof(buf), "%04u", (unsigned)v);
    return String(buf);
  }

  bool isPairAuthorized(const String& provided) const {
    if (!pairRequired_) return true;
    String p = provided;
    p.trim();
    p.toUpperCase();
    return p.length() > 0 && p.equalsIgnoreCase(pairCode_);
  }

  void startMdnsAdvert() {
    if (mdnsStarted_) MDNS.end();
    if (MDNS.begin(mdnsHost_.c_str())) {
      MDNS.setInstanceName(deviceName_.c_str());
      MDNS.addService("ainotch", "tcp", 80);
      MDNS.addServiceTxt("ainotch", "tcp", "id", deviceId_.c_str());
      MDNS.addServiceTxt("ainotch", "tcp", "name", deviceName_.c_str());
      MDNS.addServiceTxt("ainotch", "tcp", "host", mdnsHost_.c_str());
      MDNS.addServiceTxt("ainotch", "tcp", "pair", pairRequired_ ? "1" : "0");
#ifdef BOARD_ESP32_8048S043C
      MDNS.addServiceTxt("ainotch", "tcp", "board", "esp32-8048s043c");
#else
      MDNS.addServiceTxt("ainotch", "tcp", "board", "esp32s3-s3cam");
#endif
      MDNS.addServiceTxt("ainotch", "tcp", "ver", "2.0");
      MDNS.addService("http", "tcp", 80);
      mdnsStarted_ = true;
      Serial.printf("[mDNS] Advertising '%s' at http://%s.local (_ainotch._tcp, id=%s, pair=%s)\n",
                    deviceName_.c_str(), mdnsHost_.c_str(), deviceId_.c_str(),
                    pairRequired_ ? "required" : "open");
    }
  }

  void loadConfigFromNvs() {
    prefs_.begin("ainotch", true);
    uint8_t bri = prefs_.getUChar("bri", 245);
    bool rot180 = prefs_.getBool("rot180", false);
    uint8_t skin = prefs_.getUChar("skin", (uint8_t)SKIN_SILVER_COFFEE);
    if (skin >= SKIN_COUNT) skin = SKIN_SILVER_COFFEE;

    String savedName = prefs_.getString("dev_name", "");
    savedName.trim();
    if (savedName.length() > 0 && savedName.length() <= 24) {
      deviceName_ = savedName;
    }
    String savedPin = prefs_.getString("pair_code", "");
    savedPin.trim();
    savedPin.toUpperCase();
    if (savedPin.length() >= 4 && savedPin.length() <= 8) {
      pairCode_ = savedPin;
    }
    pairRequired_ = prefs_.getBool("pair_req", true);

    gState.update([bri, rot180, skin](IslandState& s) {
      s.brightness = max<uint8_t>(25, bri);
      s.rotate180 = rot180;
      s.skin = (SkinId)skin;
    });
    syncIdentityToState();

    savedWifis_.clear();
    uint8_t count = prefs_.getUChar("w_cnt", 0);
    if (count > MAX_SAVED_WIFIS) count = MAX_SAVED_WIFIS;
    for (uint8_t i = 0; i < count; i++) {
      char ks[12], kp[12];
      snprintf(ks, sizeof(ks), "w_s%u", i);
      snprintf(kp, sizeof(kp), "w_p%u", i);
      String s = prefs_.getString(ks, "");
      String p = prefs_.getString(kp, "");
      if (s.length() > 0) {
        savedWifis_.push_back({s, p});
      }
    }
    prefs_.end();
    Serial.printf("[Identity] Device='%s' ID=%s Host=%s.local PairLock=%s PIN=%s\n",
                  deviceName_.c_str(), deviceId_.c_str(), mdnsHost_.c_str(),
                  pairRequired_ ? "ON" : "OFF", pairCode_.c_str());
    Serial.printf("[WiFi] Loaded %u saved WiFi network(s) from NVS.\n", (unsigned)savedWifis_.size());
  }

  void persistWifisToNvs() {
    prefs_.begin("ainotch", false);
    uint8_t count = min<size_t>(savedWifis_.size(), MAX_SAVED_WIFIS);
    prefs_.putUChar("w_cnt", count);
    for (uint8_t i = 0; i < count; i++) {
      char ks[12], kp[12];
      snprintf(ks, sizeof(ks), "w_s%u", i);
      snprintf(kp, sizeof(kp), "w_p%u", i);
      prefs_.putString(ks, savedWifis_[i].ssid);
      prefs_.putString(kp, savedWifis_[i].pass);
    }
    prefs_.end();
  }

  void addOrUpdateWifi(const String& ssid, const String& pass) {
    if (ssid.isEmpty()) return;
    // Remove duplicate if already present, then insert at front (highest priority)
    for (auto it = savedWifis_.begin(); it != savedWifis_.end(); ++it) {
      if (it->ssid == ssid) {
        savedWifis_.erase(it);
        break;
      }
    }
    savedWifis_.insert(savedWifis_.begin(), {ssid, pass});
    if (savedWifis_.size() > MAX_SAVED_WIFIS) {
      savedWifis_.resize(MAX_SAVED_WIFIS);
    }
    persistWifisToNvs();
  }

  void deleteWifi(const String& ssid) {
    for (auto it = savedWifis_.begin(); it != savedWifis_.end(); ++it) {
      if (it->ssid == ssid) {
        savedWifis_.erase(it);
        break;
      }
    }
    persistWifisToNvs();
  }

  void startStationConnect() {
    if (savedWifis_.empty()) {
      startCaptivePortal();
      return;
    }

    if (apActive_) {
      dnsServer_.stop();
      WiFi.softAPdisconnect(true);
      apActive_ = false;
    }

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false); // Keep low latency for instant Mac updates!
    WiFi.setHostname(mdnsHost_.c_str());

    gState.update([](IslandState& s) {
      s.netMode = NET_CONNECTING;
      s.ipStr[0] = '\0';
    });

    // Scan once to order saved networks by signal strength (handles Home/Office/Hotspot!)
    connectOrder_.clear();
    int n = WiFi.scanNetworks(false, false, false, 200);
    if (n > 0) {
      struct Cand { int idx; int rssi; };
      std::vector<Cand> found;
      for (int i = 0; i < (int)savedWifis_.size(); i++) {
        int bestRssi = -999;
        for (int j = 0; j < n; j++) {
          if (WiFi.SSID(j) == savedWifis_[i].ssid) {
            bestRssi = max(bestRssi, (int)WiFi.RSSI(j));
          }
        }
        if (bestRssi > -999) {
          found.push_back({i, bestRssi});
        }
      }
      std::sort(found.begin(), found.end(), [](const Cand& a, const Cand& b) {
        return a.rssi > b.rssi;
      });
      for (const auto& c : found) connectOrder_.push_back(c.idx);
      WiFi.scanDelete();
    }

    // Fallback: if scan missed hidden/busy SSID, still try saved list in priority order
    if (connectOrder_.empty()) {
      for (int i = 0; i < (int)savedWifis_.size(); i++) connectOrder_.push_back(i);
    }

    connectIdx_ = 0;
    tryNextSavedWifi();
  }

  void tryNextSavedWifi() {
    if (connectIdx_ >= connectOrder_.size()) {
      connecting_ = false;
      Serial.println("[WiFi] All saved networks failed -> starting Captive Portal.");
      startCaptivePortal();
      return;
    }
    const SavedWifi& w = savedWifis_[connectOrder_[connectIdx_++]];
    Serial.printf("[WiFi] Connecting to '%s'...\n", w.ssid.c_str());
    gState.update([&w](IslandState& s) {
      strncpy(s.wifiSsid, w.ssid.c_str(), sizeof(s.wifiSsid) - 1);
      s.wifiSsid[sizeof(s.wifiSsid) - 1] = '\0';
    });
    WiFi.disconnect(false);
    WiFi.begin(w.ssid.c_str(), w.pass.c_str());
    connecting_ = true;
    connectStartMs_ = millis();
  }

  void onWifiConnected() {
    connecting_ = false;
    String ip = WiFi.localIP().toString();
    String ssid = WiFi.SSID();
    int8_t rssi = WiFi.RSSI();
    Serial.printf("[WiFi] Connected! SSID=%s IP=%s RSSI=%d\n", ssid.c_str(), ip.c_str(), rssi);

    // Start mDNS with unique hostname (ainotch-XXXX.local) + _ainotch._tcp TXT metadata
    startMdnsAdvert();

    // NTP time sync (UTC+8 China Standard Time)
    configTzTime("CST-8", "ntp.aliyun.com", "cn.pool.ntp.org", "pool.ntp.org");

    server_.begin();

    gState.update([&ip, &ssid, rssi](IslandState& s) {
      s.netMode = NET_WIFI_OK;
      s.hidePortalOverlay = false;
      strncpy(s.wifiSsid, ssid.c_str(), sizeof(s.wifiSsid) - 1);
      s.wifiSsid[sizeof(s.wifiSsid) - 1] = '\0';
      strncpy(s.ipStr, ip.c_str(), sizeof(s.ipStr) - 1);
      s.ipStr[sizeof(s.ipStr) - 1] = '\0';
      s.rssi = rssi;
      s.wifiConnectedAtMs = millis();
    });
  }

  void startCaptivePortal() {
    connecting_ = false;
    if (mdnsStarted_) {
      MDNS.end();
      mdnsStarted_ = false;
    }
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
    WiFi.softAP(apSsid_.c_str());

    dnsServer_.setErrorReplyCode(DNSReplyCode::NoError);
    dnsServer_.start(53, "*", IPAddress(192, 168, 4, 1));
    server_.begin();
    apActive_ = true;
    lastApRetryMs_ = millis();

    gState.update([this](IslandState& s) {
      s.netMode = NET_PORTAL_AP;
      strncpy(s.wifiSsid, apSsid_.c_str(), sizeof(s.wifiSsid) - 1);
      s.wifiSsid[sizeof(s.wifiSsid) - 1] = '\0';
      strncpy(s.ipStr, "192.168.4.1", sizeof(s.ipStr) - 1);
    });
    Serial.printf("[Portal] AP '%s' started at http://192.168.4.1 (PIN=%s)\n",
                  apSsid_.c_str(), pairCode_.c_str());
  }

  void applyStateJson(const JsonDocument& doc, LinkSource src) {
    // Special commands supported over both HTTP and USB Serial
    const char* cmd = doc["cmd"] | "";
    if (strcmp(cmd, "wifi_add") == 0) {
      String ssid = doc["ssid"] | "";
      String pass = doc["pass"] | "";
      if (ssid.length() > 0) {
        addOrUpdateWifi(ssid, pass);
        pendingReconnect_ = true;
        Serial.printf("{\"ok\":true,\"msg\":\"wifi_saved\",\"ssid\":\"%s\"}\n", ssid.c_str());
      }
      return;
    }
    if (strcmp(cmd, "portal") == 0) {
      gState.update([](IslandState& s) { s.forcePortalRequested = true; });
      return;
    }
    if (strcmp(cmd, "status") == 0) {
      Serial.println(buildStatusJson());
      return;
    }

    bool remoteSkinChanged = false;
    SkinId incomingSkin = SKIN_SILVER_COFFEE;
    if (doc["skin"].is<const char*>()) {
      incomingSkin = parseSkinId(doc["skin"].as<const char*>(), lastRemoteSkin_);
      const char* appName = doc["app"] | "";
      // Web console preview always forces skin; Mac heartbeat only updates skin when Mac's skin actually changes
      // so tapping/swiping skins on the ESP32 touchscreen isn't overwritten 15s later!
      bool isWebPreview = (strcmp(appName, "Web Preview") == 0);
      if (isWebPreview || !hasLastRemoteSkin_ || incomingSkin != lastRemoteSkin_) {
        remoteSkinChanged = true;
        hasLastRemoteSkin_ = true;
        lastRemoteSkin_ = incomingSkin;
      }
    }

    gState.update([&doc, src, remoteSkinChanged, incomingSkin](IslandState& s) {
      if (remoteSkinChanged) {
        s.skin = incomingSkin;
      }
      if (doc["mood"].is<const char*>()) {
        s.mood = parseMoodId(doc["mood"].as<const char*>(), s.mood);
      }
      if (doc["red"].is<int>())    s.redCount    = (uint16_t)max(0, doc["red"].as<int>());
      if (doc["yellow"].is<int>()) s.yellowCount = (uint16_t)max(0, doc["yellow"].as<int>());
      if (doc["green"].is<int>())  s.greenCount  = (uint16_t)max(0, doc["green"].as<int>());
      if (doc["app"].is<const char*>()) {
        strncpy(s.activeApp, doc["app"].as<const char*>(), sizeof(s.activeApp) - 1);
        s.activeApp[sizeof(s.activeApp) - 1] = '\0';
      }
      if (doc["host"].is<const char*>()) {
        const char* h = doc["host"].as<const char*>();
        if (h && h[0]) {
          strncpy(s.macName, h, sizeof(s.macName) - 1);
          s.macName[sizeof(s.macName) - 1] = '\0';
        }
      }
      if (doc["poke"].is<uint32_t>() || doc["poke"].is<int>()) {
        uint32_t p = doc["poke"].as<uint32_t>();
        if (p != 0) s.pokeNonce = p;
      }
      if (doc["ts"].is<int64_t>() || doc["ts"].is<double>()) {
        int64_t ts = (int64_t)doc["ts"].as<double>();
        if (ts > 1700000000LL) {
          s.macTimeOffsetSec = ts - (int64_t)(millis() / 1000UL);
          s.hasMacTime = true;
        }
      }
      if (doc["brightness"].is<int>()) {
        s.brightness = (uint8_t)constrain(doc["brightness"].as<int>(), 25, 255);
        s.configDirty = true;
      }
      if (doc["rotate180"].is<bool>()) {
        s.rotate180 = doc["rotate180"].as<bool>();
        s.configDirty = true;
      }
      s.lastSyncMs = millis();
      s.linkSource = src;
      s.localPreviewActive = false;
    });
  }

  String buildStatusJson() {
    IslandState s = gState.snapshot();
    JsonDocument doc;
    doc["device"] = "AINotchIsland-ESP32S3";
#ifdef BOARD_ESP32_8048S043C
    doc["board"] = "esp32-8048s043c";
#else
    doc["board"] = "esp32s3-s3cam";
#endif
    doc["deviceId"] = s.deviceId;
    doc["deviceName"] = s.deviceName;
    doc["hostname"] = String(s.mdnsHost) + ".local";
    doc["apSsid"] = s.apSsid;
    doc["pairRequired"] = s.pairRequired;
    doc["macName"] = s.macName;
    doc["netMode"] = (s.netMode == NET_WIFI_OK) ? "wifi"
                   : (s.netMode == NET_PORTAL_AP) ? "portal" : "connecting";
    doc["ssid"] = s.wifiSsid;
    doc["ip"] = s.ipStr;
    doc["rssi"] = s.rssi;
    doc["skin"] = kSkins[s.skin].id;
    doc["mood"] = moodToString(s.mood);
    doc["red"] = s.redCount;
    doc["yellow"] = s.yellowCount;
    doc["green"] = s.greenCount;
    doc["brightness"] = s.brightness;
    doc["rotate180"] = s.rotate180;
    doc["freeHeapKB"] = (uint32_t)(ESP.getFreeHeap() / 1024);
    doc["freePsramKB"] = (uint32_t)(ESP.getFreePsram() / 1024);

    JsonArray arr = doc["savedWifis"].to<JsonArray>();
    for (const auto& w : savedWifis_) arr.add(w.ssid);

    String out;
    serializeJson(doc, out);
    return out;
  }

  void setupHttpRoutes() {
    const char* headerKeys[] = { "X-AINotch-Pair" };
    server_.collectHeaders(headerKeys, 1);

    auto sendCors = [this]() {
      server_.sendHeader("Access-Control-Allow-Origin", "*");
      server_.sendHeader("Access-Control-Allow-Methods", "GET,POST,OPTIONS");
      server_.sendHeader("Access-Control-Allow-Headers", "Content-Type,X-AINotch-Pair");
    };

    server_.on("/", HTTP_GET, [this]() {
      server_.send_P(200, "text/html; charset=utf-8", kWebIndexHtml);
    });

    // Captive portal probe endpoints (iOS / Android / macOS / Windows)
    auto portalRedirect = [this]() {
      server_.sendHeader("Location", "http://192.168.4.1/", true);
      server_.send(302, "text/plain", "");
    };
    server_.on("/generate_204", HTTP_GET, portalRedirect);
    server_.on("/hotspot-detect.html", HTTP_GET, portalRedirect);
    server_.on("/connecttest.txt", HTTP_GET, portalRedirect);
    server_.on("/ncsi.txt", HTTP_GET, portalRedirect);
    server_.on("/fwlink", HTTP_GET, portalRedirect);

    server_.on("/api/status", HTTP_GET, [this, sendCors]() {
      sendCors();
      server_.send(200, "application/json", buildStatusJson());
    });

    server_.on("/api/state", HTTP_OPTIONS, [this, sendCors]() {
      sendCors();
      server_.send(204);
    });

    server_.on("/api/state", HTTP_POST, [this, sendCors]() {
      sendCors();
      JsonDocument doc;
      DeserializationError err = deserializeJson(doc, server_.arg("plain"));
      if (err) {
        server_.send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_json\"}");
        return;
      }
      String providedPair = server_.header("X-AINotch-Pair");
      if (providedPair.isEmpty() && doc["pair"].is<const char*>()) {
        providedPair = doc["pair"].as<const char*>();
      }
      if (!isPairAuthorized(providedPair)) {
        gState.update([](IslandState& s) { s.lastRejectedMs = millis(); });
        Serial.printf("[Auth] Rejected /api/state (wrong/missing PIN, got='%s')\n", providedPair.c_str());
        JsonDocument res;
        res["ok"] = false;
        res["error"] = "pair_code_mismatch";
        res["deviceId"] = deviceId_;
        res["deviceName"] = deviceName_;
        String out;
        serializeJson(res, out);
        server_.send(401, "application/json", out);
        return;
      }
      applyStateJson(doc, LINK_WIFI);
      server_.send(200, "application/json", "{\"ok\":true}");
    });

    server_.on("/api/device", HTTP_OPTIONS, [this, sendCors]() {
      sendCors();
      server_.send(204);
    });

    server_.on("/api/device", HTTP_POST, [this, sendCors]() {
      sendCors();
      JsonDocument doc;
      if (deserializeJson(doc, server_.arg("plain"))) {
        server_.send(400, "application/json", "{\"ok\":false,\"error\":\"invalid_json\"}");
        return;
      }
      // In AP setup mode allow direct setup; on shared WiFi require current PIN when lock is ON
      if (!apActive_) {
        String providedPair = server_.header("X-AINotch-Pair");
        if (providedPair.isEmpty() && doc["pair"].is<const char*>()) {
          providedPair = doc["pair"].as<const char*>();
        }
        if (!isPairAuthorized(providedPair)) {
          server_.send(401, "application/json", "{\"ok\":false,\"error\":\"pair_code_mismatch\"}");
          return;
        }
      }
      bool changed = false;
      bool pairRotated = false;
      if (doc["deviceName"].is<const char*>()) {
        String n = doc["deviceName"].as<const char*>();
        n.trim();
        if (n.length() >= 1 && n.length() <= 24) {
          deviceName_ = n;
          changed = true;
        }
      }
      if (doc["pairRequired"].is<bool>()) {
        pairRequired_ = doc["pairRequired"].as<bool>();
        changed = true;
      }
      if (doc["regeneratePair"].is<bool>() && doc["regeneratePair"].as<bool>()) {
        pairCode_ = generateRandomPairCode();
        changed = true;
        pairRotated = true;
      } else if (doc["newPairCode"].is<const char*>()) {
        String np = doc["newPairCode"].as<const char*>();
        np.trim();
        np.toUpperCase();
        if (np.length() >= 4 && np.length() <= 8) {
          pairCode_ = np;
          changed = true;
          pairRotated = true;
        }
      }
      if (changed) {
        persistDeviceIdentityToNvs();
        if (pairRotated) {
          gState.update([](IslandState& s) {
            s.linkSource = LINK_NONE;
            s.macName[0] = '\0';
          });
          Serial.printf("[Identity] Rotated pairCode -> %s (old Macs unbound)\n", pairCode_.c_str());
        }
      }
      JsonDocument res;
      res["ok"] = true;
      res["deviceId"] = deviceId_;
      res["deviceName"] = deviceName_;
      res["pairRequired"] = pairRequired_;
      if (pairRotated || apActive_) {
        res["pairCode"] = pairCode_;
      }
      String out;
      serializeJson(res, out);
      server_.send(200, "application/json", out);
    });

    server_.on("/api/config", HTTP_POST, [this, sendCors]() {
      sendCors();
      JsonDocument doc;
      if (deserializeJson(doc, server_.arg("plain"))) {
        server_.send(400, "application/json", "{\"ok\":false}");
        return;
      }
      gState.update([&doc](IslandState& s) {
        if (doc["brightness"].is<int>()) s.brightness = (uint8_t)constrain(doc["brightness"].as<int>(), 25, 255);
        if (doc["rotate180"].is<bool>()) s.rotate180 = doc["rotate180"].as<bool>();
        if (doc["skin"].is<const char*>()) s.skin = parseSkinId(doc["skin"].as<const char*>(), s.skin);
        s.configDirty = true;
      });
      server_.send(200, "application/json", "{\"ok\":true}");
    });

    server_.on("/api/wifi/scan", HTTP_GET, [this, sendCors]() {
      sendCors();
      int n = WiFi.scanNetworks(false, false, false, 200);
      JsonDocument doc;
      JsonArray arr = doc.to<JsonArray>();
      // Deduplicate by SSID keeping strongest RSSI
      struct NetInfo { String ssid; int rssi; bool open; };
      std::vector<NetInfo> nets;
      for (int i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        if (s.isEmpty()) continue;
        int r = WiFi.RSSI(i);
        bool open = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
        bool merged = false;
        for (auto& existing : nets) {
          if (existing.ssid == s) {
            if (r > existing.rssi) existing.rssi = r;
            merged = true;
            break;
          }
        }
        if (!merged) nets.push_back({s, r, open});
      }
      WiFi.scanDelete();
      std::sort(nets.begin(), nets.end(), [](const NetInfo& a, const NetInfo& b) {
        return a.rssi > b.rssi;
      });
      for (size_t i = 0; i < min<size_t>(nets.size(), 15); i++) {
        JsonObject o = arr.add<JsonObject>();
        o["ssid"] = nets[i].ssid;
        o["rssi"] = nets[i].rssi;
        o["open"] = nets[i].open;
      }
      String out;
      serializeJson(doc, out);
      server_.send(200, "application/json", out);
    });

    server_.on("/api/wifi/add", HTTP_POST, [this, sendCors]() {
      sendCors();
      JsonDocument doc;
      if (deserializeJson(doc, server_.arg("plain"))) {
        server_.send(400, "application/json", "{\"ok\":false}");
        return;
      }
      String ssid = doc["ssid"] | "";
      String pass = doc["pass"] | "";
      if (ssid.isEmpty()) {
        server_.send(400, "application/json", "{\"ok\":false,\"error\":\"empty_ssid\"}");
        return;
      }
      addOrUpdateWifi(ssid, pass);
      server_.send(200, "application/json", "{\"ok\":true}");
      pendingReconnect_ = true;
    });

    server_.on("/api/wifi/delete", HTTP_POST, [this, sendCors]() {
      sendCors();
      JsonDocument doc;
      if (!deserializeJson(doc, server_.arg("plain"))) {
        String ssid = doc["ssid"] | "";
        deleteWifi(ssid);
      }
      server_.send(200, "application/json", "{\"ok\":true}");
    });

    server_.on("/api/wifi/portal", HTTP_POST, [this, sendCors]() {
      sendCors();
      server_.send(200, "application/json", "{\"ok\":true}");
      gState.update([](IslandState& s) { s.forcePortalRequested = true; });
    });

    server_.onNotFound([this]() {
      if (apActive_) {
        server_.sendHeader("Location", "http://192.168.4.1/", true);
        server_.send(302, "text/plain", "");
      } else {
        server_.send(404, "text/plain", "Not Found");
      }
    });
  }

  void pollSerialBridge() {
    while (Serial.available()) {
      char c = (char)Serial.read();
      if (c == '\r') continue;
      if (c == '\n') {
        serialLine_.trim();
        if (serialLine_.startsWith("{")) {
          JsonDocument doc;
          if (!deserializeJson(doc, serialLine_)) {
            applyStateJson(doc, LINK_USB);
          }
        }
        serialLine_ = "";
      } else if (serialLine_.length() < 512) {
        serialLine_ += c;
      }
    }
  }
};

extern WifiPortalManager gWifiPortal;
