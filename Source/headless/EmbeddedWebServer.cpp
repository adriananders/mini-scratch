// SPDX-License-Identifier: GPL-3.0-or-later
#include "EmbeddedWebServer.h"

#include <array>

namespace miniscratch
{

namespace
{
void sendHttpResponse(juce::StreamingSocket& sock,
                      int statusCode,
                      const char* statusText,
                      const char* contentType,
                      const juce::String& body)
{
    const auto utf8 = body.toRawUTF8();
    const size_t bodyLen = std::strlen(utf8);
    juce::String header;
    header << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n"
           << "Content-Type: " << contentType << "\r\n"
           << "Content-Length: " << static_cast<int>(bodyLen) << "\r\n"
           << "Cache-Control: no-store\r\n"
           << "Connection: close\r\n\r\n";

    const auto hdrUtf8 = header.toRawUTF8();
    sock.write(hdrUtf8, static_cast<int>(std::strlen(hdrUtf8)));
    if (bodyLen > 0)
        sock.write(utf8, static_cast<int>(bodyLen));
}
} // namespace

EmbeddedWebServer::EmbeddedWebServer(int port, Callbacks callbacks)
    : port_(port), callbacks_(std::move(callbacks))
{
}

EmbeddedWebServer::~EmbeddedWebServer()
{
    stop();
}

bool EmbeddedWebServer::start()
{
    stop();
    listenSocket_ = std::make_unique<juce::StreamingSocket>();
    if (! listenSocket_->createListener(port_, "0.0.0.0"))
    {
        listenSocket_.reset();
        return false;
    }
    running_.store(true, std::memory_order_release);
    thread_ = std::thread(&EmbeddedWebServer::serverLoop, this);
    return true;
}

void EmbeddedWebServer::stop()
{
    running_.store(false, std::memory_order_release);
    if (listenSocket_ != nullptr)
        listenSocket_->close();
    if (thread_.joinable())
        thread_.join();
    listenSocket_.reset();
}

void EmbeddedWebServer::serverLoop()
{
    while (running_.load(std::memory_order_acquire))
    {
        if (listenSocket_ == nullptr)
            break;

        const int ready = listenSocket_->waitUntilReady(true, 200);
        if (ready <= 0)
            continue;

        std::unique_ptr<juce::StreamingSocket> client(listenSocket_->waitForNextConnection());
        if (client != nullptr)
            handleClient(std::move(client));
    }
}

void EmbeddedWebServer::handleClient(std::unique_ptr<juce::StreamingSocket> client)
{
    if (client->waitUntilReady(true, 1000) <= 0)
        return;

    std::array<char, 8192> buf {};
    const int n = client->read(buf.data(), static_cast<int>(buf.size() - 1), false);
    if (n <= 0)
        return;
    buf[static_cast<size_t>(n)] = '\0';

    const juce::String req(buf.data(), static_cast<size_t>(n));
    const int firstLineEnd = req.indexOf("\r\n");
    const juce::String firstLine = (firstLineEnd > 0) ? req.substring(0, firstLineEnd) : req;
    const auto parts = juce::StringArray::fromTokens(firstLine, " ", "");
    if (parts.size() < 2)
        return;

    const juce::String& method = parts.getReference(0);
    const juce::String& path = parts.getReference(1);
    const int bodyIdx = req.indexOf("\r\n\r\n");
    const juce::String body = (bodyIdx >= 0) ? req.substring(bodyIdx + 4) : juce::String();

    if (method == "GET" && (path == "/" || path == "/index.html"))
    {
        sendHttpResponse(*client, 200, "OK", "text/html; charset=utf-8", buildIndexHtml());
    }
    else if (method == "GET" && path == "/api/status")
    {
        const juce::String json = callbacks_.getStatusJson ? callbacks_.getStatusJson() : "{}";
        sendHttpResponse(*client, 200, "OK", "application/json", json);
    }
    else if (method == "POST" && path == "/api/config")
    {
        if (callbacks_.applyConfigJson)
            callbacks_.applyConfigJson(body);
        const juce::String json = callbacks_.getStatusJson ? callbacks_.getStatusJson() : "{\"ok\":true}";
        sendHttpResponse(*client, 200, "OK", "application/json", json);
    }
    else if (method == "POST" && path == "/api/action")
    {
        const auto parsed = juce::JSON::parse(body);
        if (const auto* obj = parsed.getDynamicObject())
        {
            const juce::String act = obj->getProperty("action").toString();
            const int idx = obj->hasProperty("index") ? static_cast<int>(obj->getProperty("index")) : 0;
            if (callbacks_.triggerAction)
                callbacks_.triggerAction(act, idx);
        }
        const juce::String json = callbacks_.getStatusJson ? callbacks_.getStatusJson() : "{\"ok\":true}";
        sendHttpResponse(*client, 200, "OK", "application/json", json);
    }
    else
    {
        sendHttpResponse(*client, 404, "Not Found", "text/plain", "Not Found");
    }
}

juce::String EmbeddedWebServer::buildIndexHtml()
{
    return R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>MiniScratch Headless Control</title>
<style>
body{margin:0;padding:16px;font-family:-apple-system,BlinkMacSystemFont,sans-serif;background:#090b0f;color:#f3f6fb}
.card{background:#11151d;border:1px solid #283142;border-radius:12px;padding:14px;margin-bottom:12px}
h1{font-size:18px;margin:0 0 10px;color:#ff6b00;letter-spacing:1px}
h2{font-size:12px;text-transform:uppercase;color:#00e5ff;margin:0 0 10px;letter-spacing:1px}
.row{display:flex;justify-content:space-between;align-items:center;margin:8px 0;gap:10px}
button{background:#171d28;color:#f3f6fb;border:1px solid #3c475f;border-radius:8px;padding:8px 12px;font-weight:700;cursor:pointer}
button.on{background:rgba(255,107,0,.25);border-color:#ff6b00;color:#ffb37a}
button.rec{border-color:#ff2a85;color:#ff8cc0}
input[type=range]{flex:1;accent-color:#ff2a85}
.mono{font-family:ui-monospace,monospace;font-size:12px;color:#a7b3c7}
</style></head><body>
<h1>MINISCRATCH &middot; HEADLESS APPLIANCE</h1>
<div class="card"><h2>Live Status</h2>
  <div id="status" class="mono">Connecting...</div>
  <div class="row" style="margin-top:12px">
    <button onclick="act('random_sample')">Random Sample</button>
    <button id="recBtn" class="rec" onclick="act('toggle_rec')">Rec WAV</button>
    <button onclick="act('cal_left')">Cal L</button>
    <button onclick="act('cal_right')">Cal R</button>
  </div>
</div>
<div class="card"><h2>Battle Crossfader &amp; Slipmat</h2>
  <div class="row"><span class="mono">Cut-In</span><input id="cutIn" type="range" min="0.005" max="0.50" step="0.001" oninput="saveCfg()"><span id="cutLbl" class="mono"></span></div>
  <div class="row"><span class="mono">Slipmat</span><input id="slip" type="range" min="0" max="1" step="0.02" oninput="saveCfg()"><span id="slipLbl" class="mono"></span></div>
  <div class="row">
    <button id="hamster" onclick="tog('hamster')">Hamster</button>
    <button id="mixMode" onclick="tog('mixMode')">Mix</button>
    <button id="deck1UseCrossfader" onclick="tog('deck1UseCrossfader')">D1 Xfade</button>
    <button id="cutBeat" onclick="tog('cutBeat')">D2 Xfade</button>
    <button id="faderStart" onclick="tog('faderStart')">Fader St</button>
  </div>
</div>
<script>
let cfg={cutInLag:0.015,slipmatTightness:0.85,hamster:false,mixMode:false,deck1UseCrossfader:true,cutBeat:false,faderStart:false};
async function refresh(){
  const r=await fetch('/api/status'); const d=await r.json();
  document.getElementById('status').textContent=
    `Device: ${d.device||'Auto'} | D1: ${d.deck1} | D2: ${d.deck2} | Rec: ${d.recording?'ON':'OFF'}`;
  if(d.config){ cfg=Object.assign(cfg,d.config); syncUi(); }
  document.getElementById('recBtn').classList.toggle('on',!!d.recording);
}
function syncUi(){
  document.getElementById('cutIn').value=cfg.cutInLag;
  document.getElementById('cutLbl').textContent=(cfg.cutInLag*100).toFixed(1)+'%';
  document.getElementById('slip').value=cfg.slipmatTightness;
  document.getElementById('slipLbl').textContent=Math.round(cfg.slipmatTightness*100)+'%';
  ['hamster','mixMode','deck1UseCrossfader','cutBeat','faderStart'].forEach(k=>
    document.getElementById(k).classList.toggle('on',!!cfg[k]));
}
async function saveCfg(){
  cfg.cutInLag=parseFloat(document.getElementById('cutIn').value);
  cfg.slipmatTightness=parseFloat(document.getElementById('slip').value);
  syncUi();
  await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(cfg)});
}
async function tog(k){ cfg[k]=!cfg[k]; await saveCfg(); }
async function act(a,i=0){
  await fetch('/api/action',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({action:a,index:i})});
  refresh();
}
refresh(); setInterval(refresh,2000);
</script></body></html>)HTML";
}

} // namespace miniscratch
