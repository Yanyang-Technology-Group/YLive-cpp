#pragma once

#include "Common/MediaSource.h"
#include "Common/config.h"
#include "Http/HttpSession.h"
#include "Util/NoticeCenter.h"
#include <algorithm>
#include <iostream>

namespace YLive {
inline uint16_t port(const char *name) { return toolkit::mINI::Instance()[name]; }

inline void install() {
    using namespace mediakit;
    const std::string app = toolkit::mINI::Instance()["ylive.app"];
    const std::string key = toolkit::mINI::Instance()["ylive.key"];
    static int tag;
    auto &events = toolkit::NoticeCenter::Instance();
    events.addListener(&tag, Broadcast::kBroadcastMediaPublish, [app, key](BroadcastMediaPublishArgs) {
        const auto ip = sender.get_peer_ip();
        const bool local = ip == "127.0.0.1" || ip == "::1" || ip == "::ffff:127.0.0.1";
        ProtocolOption options;
        const bool relay = local && args.schema == "rtsp" && args.app == app &&
                           (args.stream == key + "-rtc" || args.stream == key + "-sub-rtc");
        if (relay) {
            options.enable_hls = false;
            options.enable_rtmp = false;
        }
        const bool rtmp = args.schema == "rtmp" && args.app == app &&
                          (args.stream == key || (local && args.stream == key + "-sub"));
        invoker(relay || rtmp ? "" : "Invalid YLive stream key", options);
    });
    events.addListener(&tag, Broadcast::kBroadcastMediaChanged, [app, key](BroadcastMediaChangedArgs) {
        if (sender.getSchema() == "rtmp" && sender.getMediaTuple().app == app && sender.getMediaTuple().stream == key) {
            std::cout << (bRegist ? "YLIVE_SOURCE_ONLINE\n" : "YLIVE_SOURCE_OFFLINE\n") << std::flush;
        } else if (bRegist && sender.getSchema() == "rtmp" && sender.getMediaTuple().app == app && sender.getMediaTuple().stream == key + "-sub") {
            std::cout << "YLIVE_CAPTIONS_ONLINE\n" << std::flush;
        }
    });
    events.addListener(&tag, Broadcast::kBroadcastHttpRequest, [](BroadcastHttpRequestArgs) {
        if (sender.get_local_port() != port("ylive.webRtcPort") || parser.url() != "/player.html") return;
        consumed = true;
        HttpSession::KeyValue headers;
        headers["Content-Type"] = "text/html; charset=utf-8";
        invoker(200, headers, R"HTML(<!doctype html>
<html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>YLive</title><style>
body{margin:0;background:#101b32;color:#deeaff;font:16px system-ui;display:grid;place-content:center;min-height:100vh}
video{width:min(94vw,1200px);max-height:85vh;background:#050912;border-radius:12px}p{margin:12px 0}
</style><video autoplay playsinline muted controls></video><p role="status">正在连接直播…</p>
<script>
const pc = new RTCPeerConnection();
const video = document.querySelector('video');
const status = document.querySelector('p');
const stream = new MediaStream();
video.srcObject = stream;
let session;
pc.addTransceiver('video', {direction:'recvonly'});
pc.addTransceiver('audio', {direction:'recvonly'});
pc.ontrack = ({track}) => stream.addTrack(track);
pc.onconnectionstatechange = () => {
    if (pc.connectionState === 'connected') status.textContent = '直播已连接';
    if (['failed','disconnected'].includes(pc.connectionState)) status.textContent = '连接已断开，请刷新页面重试。';
};
async function start() {
    await pc.setLocalDescription(await pc.createOffer());
    await new Promise(resolve => {
        function done() {
            pc.removeEventListener('icegatheringstatechange', check);
            clearTimeout(timeout);
            resolve();
        }
        function check() { if (pc.iceGatheringState === 'complete') done(); }
        const timeout = setTimeout(done, 2500);
        pc.addEventListener('icegatheringstatechange', check);
        check();
    });
    const reply = await fetch('/index/api/whep' + location.search, {method:'POST',
        headers:{'Content-Type':'application/sdp'}, body:pc.localDescription.sdp});
    if (reply.status !== 201) throw new Error('WHEP ' + reply.status);
    const target = new URL(reply.headers.get('Location'), location.href);
    if (target.origin === location.origin && target.pathname === '/index/api/delete_webrtc') session = target;
    await pc.setRemoteDescription({type:'answer', sdp:await reply.text()});
}
addEventListener('pagehide', () => {
    if (session) fetch(session, {method:'DELETE',keepalive:true}).catch(() => {});
    pc.close();
});
start().catch(() => { pc.close(); status.textContent = '无法播放，请确认直播已开始，再刷新页面。'; });
</script></html>)HTML");
    });
}
}
