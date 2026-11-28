#pragma once
#include <Arduino.h>

static const char WEB_UI[] PROGMEM = R"TVUI(<!doctype html>
<html lang="zh-Hant">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light">
<title>電視自動遙控器</title>
<style>
:root{--ink:#172a3a;--muted:#536674;--line:#dce5ec;--bg:#f2f6f8;--paper:#fff;--blue:#176581;--green:#1b7052;--red:#a52e35}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.65 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}
button,input,select{font:inherit}button{cursor:pointer}button:disabled{cursor:not-allowed;opacity:.6}button:hover:not(:disabled){filter:brightness(.92)}
button:focus-visible,input:focus-visible,select:focus-visible,summary:focus-visible{outline:3px solid #176581;outline-offset:3px}
[hidden]{display:none!important}.wrap{max-width:1040px;margin:auto;padding:24px 20px 40px}.top{display:flex;justify-content:space-between;align-items:center;gap:16px;margin-bottom:22px}h1{font-size:24px;line-height:1.3;margin:0}h2{font-size:19px;margin:0 0 8px}h3{font-size:16px;margin:0}
.top-right{text-align:right;font-size:12px;color:var(--muted)}.link-btn{border:0;background:none;color:var(--blue);padding:6px}
.card{background:var(--paper);border:1px solid var(--line);border-radius:8px;padding:22px;margin-bottom:18px}.intro{color:var(--muted);margin:0 0 16px;font-size:14px;max-width:72ch}.grid{display:grid;grid-template-columns:1fr 1fr;gap:24px}.grid>section{min-width:0}
.status-grid{display:grid;grid-template-columns:1fr 1fr;gap:16px}.metric{min-width:0;padding:12px 0;border-top:1px solid var(--line)}.label,.hint{font-size:12px;color:var(--muted)}.value{font-weight:650;overflow-wrap:anywhere;font-variant-numeric:tabular-nums}.detail{font-size:12px;color:var(--muted);overflow-wrap:anywhere}
.notice{padding:12px 14px;border-radius:9px;background:#e8f3f7;color:#245368;margin:12px 0;font-size:13px}.notice.warn{background:#fff1d5;color:#80520e}.notice.bad{background:#fcebed;color:#942c34}
.btn{border:1px solid transparent;border-radius:8px;padding:10px 15px;min-height:44px;font-weight:600;background:var(--blue);color:#fff}.btn.secondary{background:#f7fafb;border-color:#c5d6df;color:var(--blue)}.btn.danger{background:var(--red)}.btn.small{font-size:13px;padding:7px 10px}
.actions{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin-top:14px}.actions .hint{flex:1;min-width:160px}
.field{display:block;margin:12px 0;min-width:0}.field>span{display:block;font-weight:600;font-size:13px;margin-bottom:4px}.field input:not([type=checkbox]):not([type=color]),.field select{width:100%;min-height:44px;border:1px solid #b8cbd7;border-radius:8px;padding:8px 10px;color:var(--ink);background:#fff;font-size:16px}
.field input[type=color]{width:100%;height:44px;border:1px solid #b8cbd7;border-radius:8px;background:#fff}.field input[type=range]{accent-color:var(--blue)}input::placeholder{color:#596c7b}
.check{display:flex;gap:8px;align-items:center}.check input,.days input{accent-color:var(--blue);width:18px;height:18px;flex:none}
.inline-fields{display:grid;grid-template-columns:1fr 1fr;gap:12px}.msg{font-size:13px;min-height:20px;margin-top:10px;overflow-wrap:anywhere}.msg.error{color:var(--red)}.msg.success{color:var(--green)}.msg.pending{color:var(--blue)}
details>summary{cursor:pointer;font-weight:650;padding:7px 0}details[open]>summary{margin-bottom:8px}
.plan,.command-row{border-top:1px solid var(--line);padding:16px 0}.plan:last-of-type,.command-row:last-child{border-bottom:1px solid var(--line)}
.plan-head{display:flex;align-items:center;gap:12px}.plan-head .check{flex:none}.plan-head input[type=text]{flex:1;min-width:0}
.days{display:flex;gap:10px;flex-wrap:wrap;margin:12px 0}.days label{display:flex;align-items:center;gap:3px;min-height:44px}
.steps{list-style:none;padding:0;margin:10px 0;counter-reset:steps}.step{display:grid;grid-template-columns:24px minmax(0,1fr) auto;gap:8px;padding:4px 0;border-bottom:1px solid #e6edf1;align-items:start;counter-increment:steps}
.step::before{content:counter(steps);font-variant-numeric:tabular-nums;color:var(--muted);padding-top:10px}.step .field{margin:0 0 8px}.step-editor{min-width:0}.step-editor>summary{min-height:44px;font-weight:500;overflow-wrap:anywhere}.step-tools{display:flex;gap:4px;flex-wrap:nowrap}.step-tools button{min-width:44px;min-height:44px;border:1px solid #c5d6df;background:#f7fafb;border-radius:7px;color:var(--blue);padding:5px}.trigger-settings>summary{font-size:13px;color:var(--blue)}.plan-actions{margin:0 0 10px}
.step.editing{grid-template-columns:24px minmax(0,1fr)}.step.editing .step-tools{grid-column:2;justify-content:flex-end}
.empty{color:var(--muted);padding:12px 0;font-size:13px}.command-head{display:flex;align-items:center;justify-content:space-between;gap:12px}.command-head button{flex:none}.mono,code{font-family:ui-monospace,Consolas,monospace;font-size:13px}
.log{padding-left:20px;max-height:260px;overflow:auto;font-size:12px}.log li{padding:6px 0;overflow-wrap:anywhere}
.footer{display:flex;justify-content:space-between;gap:12px;flex-wrap:wrap;font-size:12px;color:var(--muted)}.execution{display:flex;align-items:center;justify-content:space-between;gap:8px 12px;flex-wrap:wrap;padding:12px 16px;background:var(--paper);border:1px solid var(--line);margin-bottom:16px;position:sticky;top:0;z-index:2}
.execution .msg{flex-basis:100%;margin:0}.msg:empty{display:none}.execution .detail{max-width:64ch}.tabs{display:flex;gap:6px;border-bottom:1px solid var(--line);margin:20px 0 18px}.tabs button{flex:1;min-height:48px;padding:10px 6px;border:0;border-bottom:3px solid transparent;background:transparent;color:var(--muted);font-weight:600}.tabs button[aria-selected=true]{border-bottom-color:var(--blue);color:var(--blue);background:#e8f3f7}
.settings-block{padding:20px 0;border-top:1px solid var(--line)}.protocol-help{margin:16px 0}.command-row summary{font-size:15px;overflow-wrap:anywhere}.command-head{margin-top:12px}.status-title{display:flex;justify-content:space-between;gap:12px;flex-wrap:wrap}.status-title .hint{font-weight:400}
.panel,.steps,.field{scroll-margin-top:96px}
@media(max-width:700px){.grid{grid-template-columns:1fr;gap:0}.wrap{padding:18px 13px 30px}.card{padding:16px}h1{font-size:20px}.top{align-items:flex-start}.top-right{max-width:125px}.inline-fields{gap:8px}}
@media(max-width:440px){.status-grid{grid-template-columns:1fr}.inline-fields{grid-template-columns:1fr}.plan-head{flex-wrap:wrap}.plan-head input[type=text]{flex-basis:100%}.actions>.btn{flex:1}#manual-controls{display:grid;grid-template-columns:repeat(2,minmax(0,1fr))}#manual-controls .empty{grid-column:1/-1}}
@media(prefers-reduced-motion:no-preference){.btn,.step-tools button{transition:background-color .15s ease-out,filter .15s ease-out}}
</style>
</head>
<body>
<main class="wrap">
<header class="top"><h1>電視自動遙控器</h1><div class="top-right"><div id="refresh-label">正在讀取裝置</div><button class="link-btn" id="logout" type="button">登出</button></div></header>
<div id="connection-error" class="notice bad" role="alert" hidden></div>
<div id="storage-error" class="notice bad" role="alert" hidden>保存空間異常，自動排程與序列暫停。請查看事件紀錄。</div>
<div class="execution"><div><strong id="execution-state" role="status">沒有序列執行中</strong><div class="detail" id="execution-detail"></div></div><button class="btn danger" id="stop" type="button">停止序列與佇列</button><div id="stop-msg" class="msg" role="status"></div></div>
<section class="card">
<h2 class="status-title"><span id="device-state">正在讀取狀態</span><span class="hint">平時離線 · 每 24 小時校時</span></h2>
<div class="status-grid">
<div class="metric"><div class="label">台灣時間 · UTC+8</div><div class="value" id="clock-now">—</div><div class="detail" id="clock-detail"></div></div>
<div class="metric"><div class="label">下一筆排程</div><div class="value" id="next-event">—</div><div class="detail" id="schedule-state"></div></div>
</div>
<div id="clock-notice" class="notice bad" role="status" hidden></div>
<div id="rollback-panel" class="notice warn" hidden>時間早於已保存的觸發紀錄，排程暫停。請確認日期正確後恢復基準。<div class="actions"><button class="btn secondary" id="rebase" type="button">修正日期後恢復排程</button></div><div id="rebase-msg" class="msg" role="status"></div></div>
</section>
<nav class="tabs" role="tablist" aria-label="管理功能">
<button id="tab-overview" role="tab" aria-selected="true" aria-controls="view-overview" data-page="overview" type="button">日常操作</button>
<button id="tab-schedules" role="tab" aria-selected="false" aria-controls="view-schedules" tabindex="-1" data-page="schedules" type="button">排程</button>
<button id="tab-commands" role="tab" aria-selected="false" aria-controls="view-commands" tabindex="-1" data-page="commands" type="button">指令</button>
<button id="tab-settings" role="tab" aria-selected="false" aria-controls="view-settings" tabindex="-1" data-page="settings" type="button">裝置設定</button>
</nav>
<div id="view-overview" class="panel" role="tabpanel" aria-labelledby="tab-overview">
<section class="card">
<h2>手動遙控</h2><p class="intro">按一下發送一次。序列執行或排隊時，需先停止才能手動遙控。</p>
<div id="manual-controls" class="actions"></div><div id="command-msg" class="msg" role="status" aria-live="polite"></div>
<div class="actions"><button class="btn secondary" data-open="commands" type="button">管理紅外線指令</button><span class="hint">每次至少間隔 1.2 秒，不自動重試。紅外線無法確認電視是否收到。</span></div><div id="last-event" class="detail"></div>
</section>
<section class="card"><details><summary>最近事件紀錄</summary><ul id="event-log" class="log"></ul><p class="hint">最近 16 筆紀錄，重啟清空。排程另有持久防重複紀錄；重啟不接續未完成序列。</p></details></section>
</div>
<div id="view-commands" class="panel" role="tabpanel" aria-labelledby="tab-commands" hidden>
<section class="card">
<h2>紅外線指令</h2><p class="intro">新增並儲存 → 回「日常操作」逐一測試 → 在「排程」選用。最多 24 個指令。</p>
<details class="protocol-help"><summary>RC6 擷取資料如何填寫？</summary><div class="notice">Arduino-IRremote 輸出選 <strong>RC6 mode 0（20-bit）</strong>，Address 填 <code>00</code>，Command 填 <code>5C</code>（或 <code>0x5C</code>）。其他擷取值可填 <code>0C</code>、<code>57</code>、<code>58</code>。<strong>不用填 Raw，也不要填入 NEC 欄位。</strong>每次發送自動交替 toggle，連續「上、上」是兩次按鍵。請自行確認用途後命名；不支援 RC6A／36-bit。</div></details>
<form id="ir-form"><div id="commands"></div><button class="btn secondary" id="add-command" type="button">新增指令</button>
<label class="field"><span>實體按鍵短按指令</span><select id="button-command"></select></label>
<p class="hint">移除被排程引用的指令前，需先修改並保存該排程。更新指令清單會關閉自動排程，測試後再重新啟用。</p>
<div class="actions"><button class="btn" type="submit">儲存指令清單</button></div><div id="ir-msg" class="msg" role="status"></div></form>
</section>
</div>
<div id="view-schedules" class="panel" role="tabpanel" aria-labelledby="tab-schedules" hidden>
<section class="card">
<h2>每週指令排程</h2><p class="intro">每組只有一個觸發時間，依序執行步驟。下班關機請建立另一組排程；不再有開始／結束配對。</p>
<div class="notice">例如：開機 → 延遲 2 秒 → 選單 → 延遲 2 秒 → 上 → 上 → 確認。請先保存對應指令，再從步驟的下拉選單選取。</div>
<form id="schedule-form">
<label class="check"><input id="schedule-enabled" type="checkbox"><strong>啟用自動排程</strong></label>
<details class="protocol-help"><summary>步驟與排隊限制</summary><p class="hint">步驟只有紅外線指令與延遲。最多 8 組，每組 32 步驟、延遲合計最多 3600 秒。IR 指令間至少留 300 ms；延遲由前一步完成後計起。相同時間依編號排隊，最多等待 8 筆。整段序列（含延遲）綠燈快閃，結束恢復原燈號。停止不取消未來每週排程。</p></details>
<div id="plans"></div><div class="actions"><button class="btn" type="submit">儲存全部排程</button><span class="hint">狀態每 5 秒更新，不覆蓋正在編輯的輸入。儲存前的改動不會用於試跑。</span></div><div id="schedule-msg" class="msg" role="status"></div>
</form>
</section>
</div>
<div id="view-settings" class="panel" role="tabpanel" aria-labelledby="tab-settings" hidden>
<section class="card">
<h2>校時與離線運作</h2><p class="intro">開機、明顯時間異常與每 24 小時短暫連線校時，完成後斷開家用 Wi-Fi。失敗每小時重試，不自動開熱點。已有效校時的本機時鐘仍可執行排程。</p>
<div class="status-grid">
<div class="metric"><div class="label">校時用 Wi-Fi</div><div class="value" id="wifi-name">—</div><div class="detail" id="wifi-detail"></div></div>
<div class="metric"><div class="label">設定熱點 · 藍燈閃爍</div><div class="value" id="ap-state">—</div><div class="detail" id="ap-detail"></div></div>
</div>
<div id="wifi-message" class="notice" role="status"></div>
<div class="actions"><button class="btn secondary" id="sync-now" type="button">立即以 Wi-Fi 校時</button><button class="btn secondary" id="close-ap" type="button">關閉熱點，回到離線</button></div>
<div id="sync-msg" class="msg" role="status"></div><div id="offline-msg" class="msg" role="status"></div>
<div class="grid">
<section class="settings-block"><h3>用手機／電腦校時</h3><p class="intro">先確認這台手機／電腦的日期正確。會停止目前序列與佇列，略過目前分鐘，不補發舊事件。</p><button class="btn secondary" id="sync-time" type="button">套用這台手機／電腦的時間</button><div id="time-msg" class="msg" role="status"></div><p class="hint">設定完成後請關閉熱點。之後若需管理，再長按實體按鍵 3 秒。</p></section>
<section class="settings-block"><h3>校時用 Wi-Fi 帳密</h3><p class="intro">僅支援 2.4 GHz。新設定取得新 IP 後才保存，失敗保留原帳密；取得 IP 不等於 NTP 成功。</p><form id="wifi-form">
<label class="field"><span>連線目標 SSID</span><input id="wifi-ssid" type="text" autocomplete="off" autocapitalize="none" spellcheck="false" required></label>
<label class="field"><span>Wi-Fi 密碼</span><input id="wifi-password" type="password" autocomplete="new-password" maxlength="64" placeholder="同一 SSID 留白可保留密碼"></label>
<label class="check"><input id="wifi-open" type="checkbox">無密碼的開放式網路</label><div class="actions"><button class="btn" type="submit">測試並儲存 Wi-Fi</button></div><div id="wifi-msg" class="msg" role="status"></div></form><p class="hint">連線最多 20 秒，NTP 最多再等 20 秒。熱點可能換頻；若頁面斷線，重新連上設定熱點。</p></section>
</div>
<section class="settings-block"><h3>正常排程的 LED</h3><p class="intro">排程待命可自訂顏色、亮度或關閉；停用排程且無序列時不亮。序列執行期間（含延遲）固定綠燈快閃，結束恢復原本燈號，不再提供排程 LED 步驟。</p>
<form id="led-form"><div id="led-fields"></div><div id="led-current" class="detail"></div><div class="notice">燈號優先順序：<strong>序列執行綠燈快閃 → 熱點藍閃 → 需校時／校時失敗紅燈 → 正常排程綠燈（或自訂顏色）</strong>。執行快閃、藍／紅提醒使用固定亮度，不受一般 LED 關閉或亮度 0 影響。儲存異常、時間回退會停止序列；無線電故障亦有紅燈提醒。</div><div class="actions"><button class="btn" type="submit">儲存一般排程燈</button></div><div id="led-msg" class="msg" role="status"></div></form>
</section>
<section class="settings-block"><h3>設定熱點帳密</h3><p class="intro">預設 SSID 與密碼均為 ATOMLITE。與校時用 Wi-Fi、網頁管理密碼各自獨立。儲存後熱點重啟，需重新連線；不會重啟裝置或清除時間。</p><form id="ap-form">
<label class="field"><span>熱點 SSID</span><input id="ap-ssid" type="text" maxlength="32" required autocomplete="off" autocapitalize="none" spellcheck="false"></label>
<label class="field"><span>新熱點密碼</span><input id="ap-password" type="password" minlength="8" maxlength="63" autocomplete="new-password" placeholder="留白保留目前熱點密碼" aria-describedby="ap-password-hint"></label>
<p id="ap-password-hint" class="hint">SSID 最多 32 UTF-8 bytes；密碼須為 8～63 個可列印 ASCII 字元。不提供無密碼熱點。</p>
<div class="actions"><button class="btn" type="submit">儲存並套用熱點帳密</button></div><div id="ap-msg" class="msg" role="status"></div></form></section>
<section class="settings-block"><h3>網頁密碼保護</h3><p class="intro">預設不需要密碼。啟用後需登入才能管理；關閉後，能連上管理網頁的人就能控制設備。請只在可信任的網路使用。</p><div id="access-state" class="detail"></div><form id="password-form">
<label class="check"><input id="password-required" type="checkbox"><strong>網頁管理需要密碼</strong></label>
<label class="field"><span>新管理密碼</span><input id="admin-password" type="password" minlength="8" maxlength="63" autocomplete="new-password" placeholder="已有密碼時，留白保留"></label>
<label class="field"><span>再次輸入新密碼</span><input id="admin-confirm" type="password" minlength="8" maxlength="63" autocomplete="new-password"></label>
<p class="hint">管理密碼 8～63 UTF-8 bytes；中文通常每字 3 bytes。儲存後所有工作階段失效，頁面會重新開啟。</p>
<div class="actions"><button class="btn secondary" type="submit">儲存網頁密碼設定</button></div><div id="password-msg" class="msg" role="status"></div></form>
<div class="notice">忘記網頁密碼或熱點帳密：開機後按住<strong>正面大按鍵 10 秒</strong>，網頁恢復免密碼，熱點 SSID／密碼均恢復 ATOMLITE。指令、排程與校時 Wi-Fi 保留，不需 USB 或 Serial Monitor。</div></section>
<section class="settings-block"><h3>恢復全部出廠設定</h3><p class="intro">清除紅外線指令、排程、執行紀錄、校時 Wi-Fi、LED 與所有管理帳密。裝置重啟後開啟 ATOMLITE 熱點（密碼 ATOMLITE），網頁免密碼。此操作無法復原。</p>
<button class="btn danger" id="factory-reset" type="button">恢復全部出廠設定</button><div id="factory-msg" class="msg" role="status"></div></section>
</section>
</div>
<footer class="footer"><span id="firmware"></span><span id="uptime"></span><span>短按：指定指令 · 3 秒：熱點 · 10 秒：帳密復原（白燈 3 秒）</span></footer>
</main>
<script>
'use strict';
const $=id=>document.getElementById(id),MAX_COMMANDS=24,MAX_STEPS=32;
let state=null,initialized=false,polling=false,manualBusy=false,leaving=false,closingAp=false,closeTimer=null;
const modes={status:'正常排程綠燈',off:'關閉一般指示燈',color:'自訂正常顏色'};
const days=[1,2,3,4,5,6,0],dayLabels=['一','二','三','四','五','六','日'];
const defaultLed={mode:'status',brightness:64,red:0,green:255,blue:0};
function make(tag,attrs={},label){const e=document.createElement(tag);for(const [k,v] of Object.entries(attrs))e.setAttribute(k,v);if(label!==undefined)e.textContent=label;return e;}
function text(id,value){$(id).textContent=value==null?'—':String(value);}
function message(id,value,kind=''){text(id,value);$(id).className='msg '+kind;}
function confirmInline(id,prompt,label){
  const box=$(id),actions=make('div',{class:'actions',role:'group','aria-label':'操作確認'});
  const accept=make('button',{type:'button',class:'btn','data-confirm':'1'},label);
  const cancel=make('button',{type:'button',class:'btn secondary','data-cancel':'1'},'取消');
  box.className='msg';actions.append(accept,cancel);box.replaceChildren(make('p',{},prompt),actions);
  cancel.focus();
  return new Promise(resolve=>{
    const finish=accepted=>{message(id,accepted?'正在送出…':'已取消。',accepted?'pending':'');resolve(accepted);};
    accept.addEventListener('click',()=>finish(true),{once:true});
    cancel.addEventListener('click',()=>finish(false),{once:true});
  });
}
function field(label,input){const e=make('label',{class:'field'});e.append(make('span',{},label),input);return e;}
function input(type,value,attrs={}){const e=make('input',{type,...attrs});e.value=value;return e;}
function select(options,value,attrs={}){const e=make('select',attrs);for(const [v,name] of options)e.append(make('option',{value:v},name));e.value=String(value);return e;}
function bytes(s){return new TextEncoder().encode(s).length;}
function hexByte(n){return Number(n).toString(16).toUpperCase().padStart(2,'0');}
function colorHex(v){return '#'+[v.red,v.green,v.blue].map(hexByte).join('');}
function ledFields(value){const box=make('div',{class:'led-fields'}),mode=select(Object.entries(modes),value.mode,{'data-led':'mode'}),brightness=input('number',value.brightness,{min:0,max:255,step:1,required:'required','data-led':'brightness'}),color=input('color',colorHex(value),{'data-led':'color'});box.append(field('模式',mode),field('亮度（0～255）',brightness),field('顏色',color));const update=()=>{color.closest('label').hidden=mode.value!=='color';};mode.addEventListener('change',update);update();return box;}
function readLed(box){const mode=box.querySelector('[data-led=mode]').value,brightness=Number(box.querySelector('[data-led=brightness]').value),color=box.querySelector('[data-led=color]').value;if(!Number.isInteger(brightness)||brightness<0||brightness>255)throw new Error('LED 亮度須為 0～255 的整數。');return {mode,brightness,red:parseInt(color.slice(1,3),16),green:parseInt(color.slice(3,5),16),blue:parseInt(color.slice(5,7),16)};}
function commandOptions(){const options=[];if(state)state.ir.commands.forEach((c,i)=>{if(c.enabled)options.push([String(i),c.name]);});return options;}
function updateCommandSelect(e,options){const value=e.value;e.replaceChildren();for(const [v,label] of options)e.append(make('option',{value:v},label));if(options.some(([v])=>v===value))e.value=value;else if(value!==''&&value!=='255'){e.append(make('option',{value},'已移除的指令 #'+(Number(value)+1)));e.value=value;}}
function refreshSelectors(){const options=commandOptions();document.querySelectorAll('[data-step-command]').forEach(e=>{updateCommandSelect(e,options.length?options:[['','請先儲存指令']]);e.dispatchEvent(new Event('change'));});updateCommandSelect($('button-command'),[['255','不指定'],...draftCommandOptions()]);}
function draftCommandOptions(){return Array.from($('commands').children).map(row=>[row.dataset.id,row.querySelector('[data-name]').value||'未命名指令 #'+(Number(row.dataset.id)+1)]);}
function addCommand(id,command={name:'',protocol:'rc6',code:'',address:0,command:0}) {
  const row=make('details',{class:'command-row','data-id':id}),head=make('div',{class:'command-head'}),summary=make('summary');
  row.open=!command.enabled;row.append(summary);
  const remove=make('button',{type:'button',class:'btn secondary small'},'移除');head.append(make('h3',{},'指令 '+(id+1)),remove);
  const name=input('text',command.name,{maxlength:48,required:'required','data-name':'1',placeholder:'例如：選單（請自行確認）'});
  const protocol=select([['rc6','RC6 mode 0 · 20-bit'],['nec','NEC · 32-bit']],command.protocol,{'data-protocol':'1'});
  const code=input('text',command.code,{'data-code':'1',placeholder:'例如：00FFE01F',autocomplete:'off',spellcheck:'false'});
  const rc6=make('div',{class:'inline-fields'}),address=input('text',hexByte(command.address),{'data-address':'1',placeholder:'00 或 0x00',autocomplete:'off',spellcheck:'false'}),value=input('text',hexByte(command.command),{'data-command-value':'1',placeholder:'5C 或 0x5C',autocomplete:'off',spellcheck:'false'});
  rc6.append(field('Address（十六進位 00～FF）',address),field('Command（十六進位 00～FF）',value));const nec=field('NEC Raw（8 位十六進位）',code);
  row.append(head,field('名稱（最多 48 bytes）',name),field('協議',protocol),nec,rc6);
  const update=()=>{const isRc6=protocol.value==='rc6';rc6.hidden=!isRc6;nec.hidden=isRc6;code.disabled=isRc6;address.disabled=value.disabled=!isRc6;code.required=!isRc6;address.required=value.required=isRc6;summary.textContent=(name.value||'未命名指令')+' · '+(isRc6?'RC6':'NEC')+' · #'+(id+1);};
  protocol.addEventListener('change',update);name.addEventListener('input',()=>{update();refreshSelectors();});remove.addEventListener('click',()=>{row.remove();refreshSelectors();});update();$('commands').append(row);refreshSelectors();
}
function readCommands(){const values={button:$('button-command').value};for(const row of $('commands').children){const i=row.dataset.id,name=row.querySelector('[data-name]').value,protocol=row.querySelector('[data-protocol]').value;if(!name||bytes(name)>48)throw new Error('指令名稱須為 1～48 bytes。');values['en'+i]='1';values['name'+i]=name;values['protocol'+i]=protocol;values['code'+i]=row.querySelector('[data-code]').value.trim();values['address'+i]=row.querySelector('[data-address]').value.trim();values['command'+i]=row.querySelector('[data-command-value]').value.trim();if(protocol==='nec'&&!/^(?:0x)?[0-9a-f]{8}$/i.test(values['code'+i]))throw new Error('NEC 碼須為 8 位十六進位，可含 0x。');if(protocol==='rc6'&&(!/^(?:0x)?[0-9a-f]{1,2}$/i.test(values['address'+i])||!/^(?:0x)?[0-9a-f]{1,2}$/i.test(values['command'+i])))throw new Error('RC6 Address 與 Command 各須為 00～FF，可含 0x。');}return values;}
function updateStepTools(list){const rows=Array.from(list.children);rows.forEach((row,i)=>{row.querySelector('[data-up]').disabled=leaving||closingAp||i===0;row.querySelector('[data-down]').disabled=leaving||closingAp||i===rows.length-1;});}
function addStep(list,encoded='C,') {
  if(list.children.length>=MAX_STEPS){message('schedule-msg','每組最多 32 個步驟。','error');return;}
  const parts=encoded.split(','),row=make('li',{class:'step'}),editor=make('details',{class:'step-editor'}),summary=make('summary'),body=make('div'),tools=make('div',{class:'step-tools'});
  const kind=select([['C','紅外線指令'],['D','延遲秒數']],parts[0],{'data-kind':'1'});
  const options=commandOptions(),command=select(options.length?options:[['','請先儲存指令']],parts[1]||options[0]?.[0]||'',{'data-step-command':'1'});
  const seconds=input('number',parts[0]==='D'?parts[1]:2,{min:0,max:3600,step:1,'data-seconds':'1'});
  const commandField=field('已保存的指令',command),delayField=field('等待秒數（0～3600，取代預設間隔）',seconds);
  body.append(field('步驟類型',kind),commandField,delayField);
  const up=make('button',{type:'button','data-up':'1','aria-label':'步驟上移',title:'上移'},'↑'),down=make('button',{type:'button','data-down':'1','aria-label':'步驟下移',title:'下移'},'↓'),remove=make('button',{type:'button','aria-label':'移除此步驟',title:'移除'},'×');
  up.addEventListener('click',()=>{if(row.previousElementSibling)list.insertBefore(row,row.previousElementSibling);updateStepTools(list);if(up.disabled)summary.focus();else up.focus();});
  down.addEventListener('click',()=>{if(row.nextElementSibling)list.insertBefore(row.nextElementSibling,row);updateStepTools(list);if(down.disabled)summary.focus();else down.focus();});
  remove.addEventListener('click',()=>{const next=row.nextElementSibling||row.previousElementSibling;row.remove();updateStepTools(list);if(next)next.querySelector('summary').focus();});
  tools.append(up,down,remove);editor.append(summary,body);row.append(editor,tools);
  editor.addEventListener('toggle',()=>row.classList.toggle('editing',editor.open));
  const updateLabel=()=>{summary.textContent=kind.value==='C'?'指令 · '+(command.selectedOptions[0]?.textContent||'尚未選擇'):'延遲 · '+seconds.value+' 秒';};
  const update=()=>{commandField.hidden=kind.value!=='C';delayField.hidden=kind.value!=='D';command.required=kind.value==='C';seconds.required=kind.value==='D';seconds.disabled=kind.value!=='D';command.disabled=kind.value!=='C';updateLabel();};
  kind.addEventListener('change',update);command.addEventListener('change',updateLabel);seconds.addEventListener('input',updateLabel);update();list.append(row);updateStepTools(list);return row;
}
function readSteps(list){let delay=0;const result=[];for(const row of list.children){const kind=row.querySelector('[data-kind]').value;if(kind==='C'){const id=row.querySelector('[data-step-command]').value;if(id===''||!state.ir.commands[Number(id)]?.enabled)throw new Error('步驟需選擇已保存的有效指令。');result.push('C,'+id);}else if(kind==='D'){const value=row.querySelector('[data-seconds]').value,seconds=Number(value);if(value===''||!Number.isInteger(seconds)||seconds<0||seconds>3600)throw new Error('延遲須為 0～3600 秒的整數。');delay+=seconds;result.push('D,'+seconds);}else throw new Error('不支援的步驟類型，請重新載入新版韌體頁面。');}if(delay>3600)throw new Error('每組排程的延遲合計最多 3600 秒。');return result.join(';');}
function buildPlans(plans){plans.forEach((plan,i)=>{
  const box=make('details',{class:'plan'});if(i===0)box.open=true;
  const summary=make('summary');box.append(summary);
  const en=input('checkbox','',{id:'p'+i+'en'});en.checked=plan.enabled;
  const name=input('text',plan.name,{id:'p'+i+'name',maxlength:48,placeholder:'例如：上班開機流程'});
  const head=make('div',{class:'plan-head'}),label=make('label',{class:'check'});label.append(en,make('span',{},'啟用此組'));head.append(label,field('排程名稱',name));box.append(head);
  const trigger=make('details',{class:'trigger-settings'}),triggerSummary=make('summary');
  const weekday=make('div',{class:'days',role:'group','aria-label':'排程 '+(i+1)+' 的觸發星期'});
  days.forEach((d,j)=>{const check=input('checkbox','',{id:'p'+i+'d'+d});check.checked=!!(plan.days&(1<<d));const label=make('label');label.append(check,make('span',{},dayLabels[j]));weekday.append(label);});
  const when=input('time',plan.time||'08:00',{id:'p'+i+'time',step:60,required:'required'}),gap=input('number',plan.gapSeconds,{id:'p'+i+'gap',min:0,max:3600,step:1,required:'required'});
  const updateTrigger=()=>{triggerSummary.textContent='編輯觸發設定 · '+when.value+' · 指令間隔 '+gap.value+' 秒';};
  trigger.append(triggerSummary,weekday,field('觸發時間（台灣時間）',when),field('預設指令間隔秒數（0～3600）',gap));
  when.addEventListener('change',updateTrigger);gap.addEventListener('input',updateTrigger);updateTrigger();
  const updateSummary=()=>summary.textContent='排程 '+(i+1)+' · '+(name.value?name.value+' · '+when.value+' · '+(en.checked?'此組已啟用':'此組已停用'):'尚未設定');
  name.addEventListener('input',updateSummary);en.addEventListener('change',updateSummary);when.addEventListener('change',updateSummary);updateSummary();
  const list=make('ol',{class:'steps',id:'p'+i+'steps'});if(plan.steps)plan.steps.split(';').forEach(s=>addStep(list,s));
  const actions=make('div',{class:'actions plan-actions'}),add=make('button',{type:'button',class:'btn secondary'},'新增步驟'),run=make('button',{type:'button',class:'btn secondary','data-run':i},'試跑已保存序列');
  add.addEventListener('click',()=>{const row=addStep(list);if(row){row.querySelector('details').open=true;row.querySelector('select').focus();}});
  const runMsg='run-msg-'+i;
  run.addEventListener('click',()=>perform(runMsg,run,async()=>{if(!await confirmInline(runMsg,'立即試跑排程 '+(i+1)+' 已保存的序列？未儲存的編輯不會套用，指令將實際發送。','確認試跑'))return;const r=await post('/api/run',{id:String(i)});message(runMsg,r.message,'success');await refresh();}));
  actions.append(run,add);box.append(actions,make('div',{id:runMsg,class:'msg',role:'status'}),trigger,make('p',{class:'hint'},'相鄰指令沒有延遲步驟時，使用本組預設間隔（預設 2 秒）。有延遲步驟就取代預設間隔、不額外累加；0 秒也會取代，仍保留最低 300 ms 發送保護。點步驟名稱展開編輯。'),list);$('plans').append(box);
});}
function fillForms(s){s.ir.commands.forEach((c,i)=>{if(c.enabled)addCommand(i,c);});refreshSelectors();$('button-command').value=String(s.ir.button);buildPlans(s.scheduler.plans);$('schedule-enabled').checked=s.scheduler.enabled;$('led-fields').append(ledFields(s.led.saved));$('wifi-ssid').value=s.wifi.ssid;$('ap-ssid').value=s.wifi.apSsid;$('password-required').checked=s.access.required;updatePasswordFields();}
function updatePasswordFields(){const required=$('password-required').checked&&!state?.access.hasPassword;$('admin-password').required=required;$('admin-confirm').required=required||!!$('admin-password').value;}
function freezeForReconnect(detail){leaving=true;message('stop-msg',detail);document.querySelectorAll('input,select,button:not([data-page]):not([data-open])').forEach(e=>e.disabled=true);text('refresh-label','已停止更新 · 請重新連線');}
function finishCloseWatch(){closingAp=false;clearInterval(closeTimer);closeTimer=null;}
function checkCloseResult(s){if(!closingAp)return;if(s.wifi.apCloseFailed||s.wifi.radioFault){finishCloseWatch();message('offline-msg','熱點／無線電關閉失敗，請查看事件紀錄後重試。','error');}else if(!s.wifi.ap&&!s.wifi.apClosing){finishCloseWatch();const detail=s.wifi.radioOff?'裝置已回報熱點與無線電關閉。':'裝置已回報熱點關閉；校時仍可短暫使用家用 Wi-Fi。';message('offline-msg',detail,'success');freezeForReconnect(detail+' 畫面保留最後資料，長按按鍵 3 秒可重新管理。');}else if(!s.wifi.apClosing&&s.wifi.ap){finishCloseWatch();message('offline-msg','關閉操作已取消，熱點仍開啟。');}updateActionState();}
function updateManual(){const controls=$('manual-controls');controls.replaceChildren();const options=commandOptions();if(!options.length)controls.append(make('span',{class:'empty'},'尚未保存指令。按「管理紅外線指令」新增並儲存後，即可在這裡測試。'));for(const [id,name] of options){const button=make('button',{type:'button',class:'btn secondary'},name);button.disabled=leaving||closingAp||manualBusy||!!state?.execution.busy;button.addEventListener('click',async()=>{if(manualBusy||leaving||closingAp)return;manualBusy=true;updateManual();message('command-msg','正在發送…','pending');try{const r=await post('/api/command',{id});message('command-msg',r.message,'success');await refresh();}catch(e){message('command-msg',e.message+'；若回應遺失，指令仍可能已發送，請先觀察電視，不會自動重試。','error');}finally{manualBusy=false;updateManual();}});controls.append(button);}}
function render(s){
  text('clock-now',s.clock.now);text('clock-detail',s.clock.source+' · 最近校時：'+s.clock.lastSync);
  const syncing=['connecting','ntp'].includes(s.clock.syncPhase),failed=s.clock.syncFailed;
  text('wifi-name',s.wifi.ssid||'尚未設定');
  text('wifi-detail',s.wifi.connected?'正在連線校時 · IP：'+s.wifi.ip:s.wifi.trial||syncing?'正在嘗試連線校時':s.wifi.radioFault?'無線電關閉失敗，請查看紀錄':failed?'本次校時失敗 · 約 '+Math.ceil(s.clock.nextSyncSec/60)+' 分鐘後重試':s.wifi.radioOff?'無線電已關閉 · 約 '+Math.ceil(s.clock.nextSyncSec/3600)+' 小時後校時':'家用 Wi-Fi 已斷開，僅保留設定熱點');
  text('ap-state',s.wifi.ap?'已開啟':'已關閉');text('ap-detail',s.wifi.ap?s.wifi.apSsid+' · http://'+s.wifi.apIp:'長按實體按鍵 3 秒可開啟');
  text('access-state',s.access.required?'目前已啟用網頁密碼保護':'目前網頁免密碼，連上管理網頁即可操作');$('logout').hidden=!s.access.required;updatePasswordFields();
  text('next-event',s.scheduler.next);text('schedule-state',s.scheduler.enabled?'自動排程已啟用；需有效時間且無儲存異常':'自動排程已停用');
  text('wifi-message',s.wifi.message);text('last-event',s.lastEvent);$('storage-error').hidden=s.storageOk;
  text('device-state',!s.storageOk?'儲存異常，排程暫停':s.clock.rollback?'時間基準待確認':!s.clock.valid?'尚未校時，排程暫停':failed?'校時失敗，排程仍使用本機時間':s.wifi.radioFault?'Wi-Fi 無線電尚未成功關閉':s.execution.busy?'正在執行序列':s.scheduler.enabled?'排程待命':'自動排程已停用');
  $('clock-notice').hidden=s.clock.valid&&!failed&&!s.wifi.radioFault;text('clock-notice',(!s.clock.valid?'尚無可信時間，自動排程暫停。':failed?'最近校時失敗；既有本機時間仍持續運作。':'Wi-Fi 無線電關閉失敗。')+(syncing?' 正在嘗試 Wi-Fi 校時。':' 在「裝置設定」更新 Wi-Fi，或用手機／電腦校時。'));
  $('rollback-panel').hidden=!s.clock.rollback;
  const x=s.execution,active=x.plan!==255; text('execution-state',active?'執行中：'+(s.scheduler.plans[x.plan].name||'排程 '+(x.plan+1)):x.busy?'正在啟動序列':'沒有序列執行中');
  updateActionState();
  text('execution-detail',(active?'步驟 '+Math.min(x.step,s.scheduler.plans[x.plan].steps.split(';').length)+' · ':'')+'等待 '+x.queued+' 筆');
  text('led-current','目前一般燈設定：'+modes[s.led.current.mode]+' · 亮度 '+s.led.current.brightness+'（執行快閃與藍／紅提醒優先）');
  text('firmware','韌體 '+s.firmware);text('uptime','已運作 '+Math.floor(s.uptimeSec/3600)+' 小時 '+Math.floor(s.uptimeSec%3600/60)+' 分');
  $('event-log').replaceChildren();for(const line of s.log)$('event-log').append(make('li',{},line));updateManual();refreshSelectors();
}
async function request(path,options={}){const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),15000);try{const response=await fetch(path,{cache:'no-store',credentials:'same-origin',...options,signal:controller.signal});if(response.status===401){leaving=true;location.assign('/login');throw new Error('登入已失效。');}let data;try{data=await response.json();}catch(e){throw new Error('裝置回應格式不正確。');}if(!response.ok||data.ok===false)throw new Error(data.message||'請求失敗（HTTP '+response.status+'）');return data;}catch(e){if(e.name==='AbortError')throw new Error('等待回應逾時，請確認裝置狀態再操作。');throw e;}finally{clearTimeout(timer);}}
async function post(path,values){if(!state?.csrf)throw new Error('尚未取得工作階段，請等候狀態載入。');return request(path,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded;charset=UTF-8','X-CSRF-Token':state.csrf},body:new URLSearchParams(values).toString()});}
async function refresh(){if(polling||leaving)return;polling=true;try{const s=await request('/api/state');if(leaving)return;if(!s.ir?.commands||!s.scheduler?.plans||!s.scheduler.plans.every(p=>Number.isInteger(p.gapSeconds)&&p.gapSeconds>=0&&p.gapSeconds<=3600)||!s.execution||!s.led||!s.clock?.syncPhase||!s.access||typeof s.wifi.apSsid!=='string'||typeof s.wifi.apClosing!=='boolean')throw new Error('裝置資料不完整，請確認韌體版本。');state=s;if(!initialized){fillForms(s);initialized=true;}render(s);$('connection-error').hidden=true;text('refresh-label','已更新 '+new Date().toLocaleTimeString('zh-TW',{hour12:false}));checkCloseResult(s);}catch(e){if(closingAp){finishCloseWatch();message('offline-msg','等待關閉結果時無法讀取裝置：'+e.message+'；無法從網頁確認是否關閉。','error');freezeForReconnect('關閉請求已受理後連線中斷；若仍看見設定熱點，請重新連線確認或重試。');}else if(!leaving){text('connection-error','無法更新狀態：'+e.message+'。畫面保留最後資料。請連回設定熱點；平時離線時網頁無法管理，長按按鍵 3 秒可開啟熱點。');$('connection-error').hidden=false;text('refresh-label','連線暫時中斷');}}finally{polling=false;}}
function updateActionState(){if(!state)return;const syncing=['connecting','ntp'].includes(state.clock.syncPhase),set=(button,disabled)=>button.disabled=!!(leaving||closingAp||button.dataset.pending||disabled);document.querySelectorAll('button:not([data-page]):not([data-open])').forEach(b=>set(b,false));set($('stop'),!state.execution.busy);set($('sync-now'),syncing||state.wifi.trial||!state.wifi.ssid);set($('close-ap'),syncing||state.wifi.trial||!state.wifi.ap);set($('sync-time'),state.wifi.trial);set($('ap-form').querySelector('button[type=submit]'),syncing||state.wifi.trial);document.querySelectorAll('[data-run],#ir-form button[type=submit],#schedule-form button[type=submit],#led-form button[type=submit]').forEach(b=>set(b,state.execution.busy));document.querySelectorAll('[data-run]').forEach(b=>set(b,state.execution.busy||!state.storageOk||state.clock.rollback||!state.scheduler.plans[Number(b.dataset.run)].steps));document.querySelectorAll('#manual-controls button').forEach(b=>set(b,state.execution.busy||manualBusy));document.querySelectorAll('.steps').forEach(updateStepTools);}
async function perform(msg,button,operation){if(button.disabled)return;button.dataset.pending='1';button.disabled=true;message(msg,'正在處理…','pending');try{await operation();}catch(e){message(msg,e.message,'error');}finally{delete button.dataset.pending;if(!leaving)button.disabled=false;updateActionState();}}
function bindForm(id,msg,operation){$(id).addEventListener('submit',event=>{event.preventDefault();perform(msg,event.submitter||$(id).querySelector('button[type=submit]'),operation);});}
function showPage(page,focus=false){document.querySelectorAll('.panel').forEach(e=>e.hidden=e.id!=='view-'+page);document.querySelectorAll('[data-page]').forEach(e=>{const selected=e.dataset.page===page;e.setAttribute('aria-selected',String(selected));e.tabIndex=selected?0:-1;if(selected&&focus)e.focus();});}
document.querySelectorAll('[data-page]').forEach(e=>{e.addEventListener('click',()=>showPage(e.dataset.page));e.addEventListener('keydown',event=>{const tabs=Array.from(document.querySelectorAll('[data-page]')),i=tabs.indexOf(e);let next;if(event.key==='ArrowRight')next=(i+1)%tabs.length;else if(event.key==='ArrowLeft')next=(i+tabs.length-1)%tabs.length;else if(event.key==='Home')next=0;else if(event.key==='End')next=tabs.length-1;else return;event.preventDefault();showPage(tabs[next].dataset.page,true);});});
document.querySelectorAll('[data-open]').forEach(e=>e.addEventListener('click',()=>showPage(e.dataset.open,true)));
document.addEventListener('invalid',event=>{const panel=event.target.closest('.panel');if(panel)showPage(panel.id.slice(5));for(let parent=event.target.parentElement;parent;parent=parent.parentElement)if(parent.tagName==='DETAILS')parent.open=true;},true);
$('add-command').addEventListener('click',()=>{let id=0;const used=new Set(Array.from($('commands').children).map(e=>Number(e.dataset.id)));while(used.has(id))id++;if(id>=MAX_COMMANDS){message('ir-msg','最多 24 個指令，請移除不需要的指令。','error');return;}addCommand(id);$('commands').lastElementChild.querySelector('[data-name]').focus();});
bindForm('ir-form','ir-msg',async()=>{const r=await post('/api/ir',readCommands());$('schedule-enabled').checked=false;message('ir-msg',r.message,'success');await refresh();});
bindForm('schedule-form','schedule-msg',async()=>{const values={};if($('schedule-enabled').checked)values.enabled='1';for(let i=0;i<8;i++){const name=$('p'+i+'name').value,en=$('p'+i+'en').checked,gapValue=$('p'+i+'gap').value,gap=Number(gapValue);if(gapValue===''||!Number.isInteger(gap)||gap<0||gap>3600)throw new Error('排程 '+(i+1)+' 指令間隔須為 0～3600 秒的整數。');let mask=0;for(let d=0;d<7;d++)if($('p'+i+'d'+d).checked)mask|=1<<d;const steps=readSteps($('p'+i+'steps'));if(bytes(name)>48)throw new Error('排程名稱最多 48 bytes。');if(en&&(!name||!mask||!steps))throw new Error('排程 '+(i+1)+' 啟用時需名稱、星期與至少一個步驟。');if(en)values['en'+i]='1';values['name'+i]=name;values['day'+i]=String(mask);values['time'+i]=$('p'+i+'time').value;values['gap'+i]=String(gap);values['steps'+i]=steps;}const r=await post('/api/schedules',values);message('schedule-msg',r.message,'success');await refresh();});
bindForm('led-form','led-msg',async()=>{const r=await post('/api/led',readLed($('led-fields')));message('led-msg',r.message,'success');await refresh();});
$('stop').addEventListener('click',()=>perform('stop-msg',$('stop'),async()=>{const r=await post('/api/stop',{});message('stop-msg',r.message,'success');await refresh();}));
$('sync-time').addEventListener('click',()=>perform('time-msg',$('sync-time'),async()=>{if(state?.execution.busy&&!confirm('校時會停止目前序列與佇列，確定繼續？')){message('time-msg','已取消。');return;}const r=await post('/api/time',{epoch:String(Math.floor(Date.now()/1000))});message('time-msg',r.message,'success');await refresh();}));
$('sync-now').addEventListener('click',()=>perform('sync-msg',$('sync-now'),async()=>{const r=await post('/api/calibrate',{});message('sync-msg',r.message,'success');await refresh();}));
$('close-ap').addEventListener('click',()=>perform('offline-msg',$('close-ap'),async()=>{if(!await confirmInline('offline-msg','關閉熱點後此頁會斷線，執行中的序列不會停止。之後長按按鍵 3 秒可重新管理，確定關閉？','確認關閉熱點'))return;const r=await post('/api/offline',{});closingAp=true;message('offline-msg',r.message+' 正在等待關閉結果…','pending');updateActionState();closeTimer=setInterval(refresh,500);}));
$('rebase').addEventListener('click',()=>perform('rebase-msg',$('rebase'),async()=>{if(!confirm('請確認日期正確。重新建立基準會略過目前分鐘，確定恢復？')){message('rebase-msg','已取消。');return;}const r=await post('/api/rebase',{});message('rebase-msg',r.message,'success');await refresh();}));
bindForm('wifi-form','wifi-msg',async()=>{const ssid=$('wifi-ssid').value,password=$('wifi-password').value,open=$('wifi-open').checked;if(!ssid||bytes(ssid)>32)throw new Error('SSID 須為 1～32 bytes。');if(ssid!==state.wifi.ssid&&!password&&!open)throw new Error('更換 SSID 請輸入密碼，或勾選開放式網路。');const r=await post('/api/wifi',{ssid,password,open:open?'1':'0'});$('wifi-password').value='';message('wifi-msg',r.message,'success');await refresh();});
$('wifi-open').addEventListener('change',()=>{$('wifi-password').disabled=$('wifi-open').checked;if($('wifi-open').checked)$('wifi-password').value='';});
$('password-required').addEventListener('change',updatePasswordFields);$('admin-password').addEventListener('input',updatePasswordFields);
bindForm('password-form','password-msg',async()=>{const password=$('admin-password').value,enabled=$('password-required').checked;if(password!==$('admin-confirm').value)throw new Error('兩次密碼不同。');if(password&&(bytes(password)<8||bytes(password)>63))throw new Error('管理密碼須為 8～63 bytes。');if(enabled&&!password&&!state.access.hasPassword)throw new Error('首次啟用密碼保護，請設定新密碼。');if(!enabled&&state.access.required&&!confirm('關閉後，能連上管理網頁的人就能操作設備。確定關閉密碼保護？')){message('password-msg','已取消。');return;}const r=await post('/api/password',{password,enabled:enabled?'1':'0'});$('admin-password').value=$('admin-confirm').value='';message('password-msg',r.message,'success');freezeForReconnect('網頁密碼設定已更新，頁面即將重新開啟。');setTimeout(()=>location.assign('/'),800);});
bindForm('ap-form','ap-msg',async()=>{const ssid=$('ap-ssid').value,password=$('ap-password').value;if(!ssid||bytes(ssid)>32||/[\x00-\x1f\x7f]/.test(ssid))throw new Error('熱點 SSID 須為 1～32 bytes，不可包含控制字元。');if(password&&!/^[\x20-\x7e]{8,63}$/.test(password))throw new Error('熱點密碼須為 8～63 個可列印 ASCII 字元。');if(state.wifi.ap&&!confirm('熱點會重啟，需重新連上「'+ssid+'」。留白密碼表示保留原密碼，確定套用？')){message('ap-msg','已取消。');return;}const r=await post('/api/ap',{ssid,password});$('ap-password').value='';message('ap-msg',r.message,'success');if(state.wifi.ap)freezeForReconnect('請重新連上「'+ssid+'」，再開啟管理頁；畫面保留最後資料。');else await refresh();});
$('factory-reset').addEventListener('click',()=>perform('factory-msg',$('factory-reset'),async()=>{if(!confirm('將永久清除全部指令、排程、Wi-Fi、LED、帳密與執行紀錄，並停止目前序列。裝置會重啟，熱點帳密恢復 ATOMLITE。確定恢復出廠設定？')){message('factory-msg','已取消。');return;}const r=await post('/api/factory-reset',{confirm:'RESET'});message('factory-msg',r.message,'success');freezeForReconnect('裝置即將重啟。請連上 ATOMLITE（密碼 ATOMLITE），再開啟 http://192.168.4.1。');}));
$('logout').addEventListener('click',()=>perform('stop-msg',$('logout'),async()=>{await post('/api/logout',{});leaving=true;location.assign('/login');}));
refresh();setInterval(refresh,5000);
</script>
</body></html>)TVUI";
