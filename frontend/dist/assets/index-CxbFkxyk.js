(function(){const t=document.createElement("link").relList;if(t&&t.supports&&t.supports("modulepreload"))return;for(const n of document.querySelectorAll('link[rel="modulepreload"]'))s(n);new MutationObserver(n=>{for(const r of n)if(r.type==="childList")for(const $ of r.addedNodes)$.tagName==="LINK"&&$.rel==="modulepreload"&&s($)}).observe(document,{childList:!0,subtree:!0});function a(n){const r={};return n.integrity&&(r.integrity=n.integrity),n.referrerPolicy&&(r.referrerPolicy=n.referrerPolicy),n.crossOrigin==="use-credentials"?r.credentials="include":n.crossOrigin==="anonymous"?r.credentials="omit":r.credentials="same-origin",r}function s(n){if(n.ep)return;n.ep=!0;const r=a(n);fetch(n.href,r)}})();function z(e){if(!e||typeof e!="object")throw new Error("后端返回了空状态");const t=e;if(!t.hbm||!t.ub)throw new Error("后端状态缺少 hbm/ub，请确认后端已更新并重启");return Array.isArray(t.dataBlocks)||(t.dataBlocks=[]),Array.isArray(t.ops)||(t.ops=[]),t}async function w(e,t){let a;try{a=await fetch(e,{...t,headers:{"Content-Type":"application/json",...t?.headers??{}}})}catch(r){throw new Error(`无法访问后端 ${e}：${String(r)}`)}const s=await a.text();let n;try{n=s?JSON.parse(s):{}}catch{throw new Error(`后端返回非 JSON（HTTP ${a.status}），请确认后端已启动且静态文件没有覆盖 /api`)}if(!a.ok){const r=n;if(r?.ok===!1)return n;throw new Error(r?.error||`后端请求失败（HTTP ${a.status}）`)}return n}const y={state:async()=>z(await w("/api/state")),action:async e=>z(await w("/api/action",{method:"POST",body:JSON.stringify(e)})),validate:()=>w("/api/validate",{method:"POST",body:"{}"}),generate:()=>w("/api/generate",{method:"POST",body:"{}"}),exportDesign:async()=>w("/api/export"),importDesign:async e=>z(await w("/api/import",{method:"POST",body:JSON.stringify(e)})),loadDesignPath:async e=>z(await w("/api/load-design",{method:"POST",body:JSON.stringify({path:e})})),mlirExamples:()=>w("/api/mlir/examples"),mlirAnalyze:(e,t)=>w("/api/mlir/analyze",{method:"POST",body:JSON.stringify({example:e,n:t})}),analyzeCode:(e,t)=>w("/api/analyze-code",{method:"POST",body:JSON.stringify({code:e,n:t})})},L=document.querySelector("#app");let f=null,d="select",O="",m=[],g=null,q=2,p="ops",_="",Q=[],H=[],P="vector_add",k=13e4,h=null,J=!1,N="",j=131072,V=!1,x=null,X=210,A=1,T="C:\\Users\\aQy\\Desktop\\hardware-studio.json";const bt=()=>new Date().toLocaleTimeString("zh-CN",{hour12:!1});function i(e,t=!1){Q.push({time:bt(),text:e,error:t})}function c(e){return e.replace(/[&<>"']/g,t=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"})[t]??t)}function I(e){return e?`${e.grid}[${e.row},${e.col}]`:"-"}function $t(e,t,a){return"0x"+((t*e.cols+a)*e.cellBytes).toString(16).toUpperCase().padStart(4,"0")}function Y(e,t,a){return f?f[e.toLowerCase()].tiles[t]?.[a]??"":""}function ht(e){let t=0;for(const a of e)t=t*31+a.charCodeAt(0)<<0;return Math.abs(t)%360}function yt(e,t,a){return Y(e,t,a)?"memory-cell occupied":"memory-cell"}function vt(e,t,a){const s=Y(e,t,a);return s?`--cell-hue:${ht(s)};`:""}function gt(){switch(d){case"select":return"选择";case"place":return`放置 ${O}`;case"mte2":return"MTE2 · HBM → UB";case"mte3":return"MTE3 · UB → HBM";case"add":return"Vector Add";case"muls":return"Muls"}}function et(e,t,a){const s=`<div class="panel-head"><span>${e}</span><span class="muted">${a.rows}×${a.cols} · ${a.cellBytes/1024}KB/cell</span></div>`,n=Array.from({length:a.cols},($,u)=>`<th>c${u}</th>`).join(""),r=a.tiles.map(($,u)=>{const B=$.map((v,M)=>{const C=Y(t,u,M),D=g?.grid===t&&g.row===u&&g.col===M;return`<td class="${yt(t,u,M)} ${D?"selected":""}" style="${vt(t,u,M)}" data-cell="${t}:${u}:${M}">
        <span class="address">${$t(a,u,M)}</span>
        <span class="tile">${C?c(C):""}</span>
      </td>`}).join("");return`<tr><th class="row-head">r${u}</th>${B}</tr>`}).join("");return`<section class="memory-panel">${s}<table class="memory-grid"><thead><tr><th></th>${n}</tr></thead><tbody>${r}</tbody></table></section>`}function wt(){return!f||f.ops.length===0?'<div class="empty">暂无操作</div>':`<table class="ops-table"><thead><tr><th>ID</th><th>操作</th><th>源</th><th>目的</th><th>参数</th></tr></thead><tbody>${f.ops.map(t=>{const a=t.type==="Add"?`${I(t.src1)} + ${I(t.src2)}`:I(t.src1),s=t.type==="Muls"?`scalar ${t.scalar}`:t.type;return`<tr><td>${c(t.id)}</td><td>${c(t.type)}</td><td>${c(a)}</td><td>${c(I(t.dst))}</td><td>${c(s)}</td></tr>`}).join("")}</tbody></table>`}function xt(){return Q.length===0?'<div class="empty">暂无日志</div>':Q.slice(-80).map(e=>`<div class="log-line ${e.error?"error":""}"><span>${e.time}</span>${c(e.text)}</div>`).join("")}function Mt(){return _?`<pre class="code-block">${c(_)}</pre>`:'<div class="empty">尚未生成</div>'}function F(e){return typeof e!="number"||!Number.isFinite(e)?"-":`${(e/1e3).toFixed(3)} µs`}function St(e){const t=Math.pow(10,Math.floor(Math.log10(Math.max(e,1e-9)))),a=e/t;return(a<=1?1:a<=2?2:a<=5?5:10)*t}function Bt(e,t){return t>=1?`${e.toFixed(2)} µs`:`${Math.round(e*1e3)} ns`}function at(e){const t=e.lanes.length?e.lanes:["MTE2","Vector","MTE3","Scalar"],a=e.events??[],s=Math.max(1,...a.map(o=>o.end_us)),n=34,r=8,$=72,u=$+8,v=840*A,M=u+v+10,C=o=>{const b=t.indexOf(o);return r+(b<0?0:b)*n},D=o=>o==="MTE2"?"#3b82f6":o==="Vector"?"#22c55e":o==="MTE3"?"#f59e0b":o==="Sync"?"#94a3b8":"#8b5cf6",nt=26,E=r+t.length*n+6,rt=E+nt,it=t.map(o=>{const b=C(o),W=a.filter(S=>S.lane===o).map(S=>{const K=u+S.start_us/s*v;if(o==="Sync")return`<line x1="${K.toFixed(1)}" y1="${b+4}" x2="${K.toFixed(1)}" y2="${b+n-4}" stroke="#94a3b8" stroke-width="2"><title>${c(S.label)} ${S.start_us.toFixed(3)} us</title></line>`;const ft=Math.max(3,S.duration_us/s*v);return`<rect x="${K.toFixed(1)}" y="${b+4}" width="${ft.toFixed(1)}" height="${n-8}" rx="3" fill="${D(o)}"><title>${c(S.label)} ${S.start_us.toFixed(3)}-${S.end_us.toFixed(3)} us</title></rect>`}).join("");return`<text x="${$-8}" y="${b+21}" text-anchor="end" class="lane-label">${c(o)}</text>${W}`}).join(""),ot=Math.max(3,Math.min(10,Math.floor(v/120))),R=St(s/ot),Z=[],G=[],tt=[];for(let o=0;o<=s+R*.001;o+=R){const b=u+o/s*v;Z.push(`<line x1="${b.toFixed(1)}" y1="${E}" x2="${b.toFixed(1)}" y2="${E+5}" stroke="#60778b" stroke-width="1"/>`),G.push(`<text x="${b.toFixed(1)}" y="${E+16}" text-anchor="middle" class="axis-label">${Bt(o,R)}</text>`),tt.push(`<line x1="${b.toFixed(1)}" y1="${r}" x2="${b.toFixed(1)}" y2="${E}" stroke="#18283a" stroke-width="1" stroke-dasharray="2 4"/>`)}const lt=`<line x1="${u}" y1="${E}" x2="${u+v}" y2="${E}" stroke="#60778b" stroke-width="1"/>`,ct=a.filter(o=>o.lane==="Sync"&&o.duration_us>0).map(o=>{const b=u+o.start_us/s*v,W=Math.max(1,o.duration_us/s*v);return`<rect x="${b.toFixed(1)}" y="${r}" width="${W.toFixed(1)}" height="${E-r}" fill="#7c3aed" opacity="0.18"><title>sync wait ${o.start_us.toFixed(3)}-${o.end_us.toFixed(3)} us</title></rect>`}).join(""),dt=t.map(o=>`<span class="swim-legend"><i style="background:${D(o)}"></i>${c(o)}</span>`).join(""),ut=`${s.toFixed(2)} us / ${a.length} events / ${e.tile_count??0} tiles`,mt=R>=1?"µs":"ns",pt=`scale ${A.toFixed(2)}x · 单位 ${mt}`;return`<div class="swim-wrap">
    <div class="swim-head">${c(e.function??"kernel")} · ${c(e.mode??"")} · ${ut} · ${pt}</div>
    <div class="swim-legend">${dt}</div>
    <div class="swim-scroll">
      <svg viewBox="0 0 ${M} ${rt}" class="swim-svg" style="width:${M}px" role="img">
        ${tt.join("")}
        ${ct}
        ${it}
        ${lt}
        ${Z.join("")}
        ${G.join("")}
      </svg>
    </div>
  </div>`}function Et(){return`<div class="mlir-panel">
    <div class="mlir-form">
      <button data-command="fill-analysis-code">Use current design code</button>
      <label>Total elements N <input id="analysisNInput" type="number" value="${j}" /></label>
      <button data-command="analyze-code" ${V?"disabled":""}>${V?"分析中":"分析代码"}</button>
      ${x?.swimlane?'<button data-command="export-analysis">导出分析记录</button>':""}
    </div>
    <textarea id="analysisCodeInput" class="analysis-code" spellcheck="false" placeholder="Paste AscendC kernel code here, or click Use current design code">${c(N)}</textarea>
    ${x?.error?`<div class="log-line error">${c(x.error)}</div>`:""}
    ${x?.swimlane?at(x.swimlane):'<div class="empty">Swimlane appears after analysis</div>'}
  </div>`}function Tt(){const e=H.length?H.map(n=>`<option value="${c(n.id)}" ${n.id===P?"selected":""}>${c(n.name)}</option>`).join(""):'<option value="">无示例</option>',t=h?.cost,a=t?.resources_ns??{},s=t?[["预计延迟",F(t.estimated_ns)],["串行估算",F(t.serial_estimate_ns)],["模式",t.mode??"-"],["搬运字节",String(t.bytes??0)],["MTE2",F(a.MTE2)],["MTE3",F(a.MTE3)],["Vector",F(a.VECTOR)]].map(([n,r])=>`<div class="cost-item"><span>${c(n)}</span><b>${c(r)}</b></div>`).join(""):"";return`<div class="mlir-panel">
    <div class="mlir-form">
      <select id="mlirExampleSelect">${e}</select>
      <label>N <input id="mlirNInput" type="number" value="${k}" /></label>
      <button data-command="analyze-mlir" ${J?"disabled":""}>${J?"分析中…":"分析"}</button>
      ${h?.code?'<button data-command="show-mlir-code">查看代码</button>':""}
    </div>
    ${h?.error?`<div class="log-line error">${c(h.error)}</div>`:""}
    ${t?`<div class="cost-grid">${s}</div>${t.warnings?.length?`<div class="muted">${t.warnings.map(c).join("；")}</div>`:""}`:'<div class="empty">选择 MLIR 示例，输入运行时长度后分析</div>'}
    ${h?.swimlane?at(h.swimlane):""}
  </div>`}function l(){if(!f){L.innerHTML='<div class="loading">Loading backend…</div>';return}const e=m.length?m.map(I).join(" → "):"无",t=g?`${I(g)} · ${Y(g.grid,g.row,g.col)||"空"}`:"未选择",a=f.dataBlocks??[];L.innerHTML=`
  <div class="studio">
    <header class="topbar">
      <div class="brand"><div class="mark">HS</div><div><h1>AscendC Hardware Studio</h1><div class="brand-sub">HBM · UB · MTE</div></div></div>
      <nav class="actions">
        <button data-command="new">新建</button>
        <button data-command="import">导入</button>
        <button data-command="export">导出</button>
        <input id="designPathInput" class="path-input" value="${c(T)}" placeholder="设计 JSON 路径" />
        <button data-command="load-design">载入设计</button>
        <button data-command="validate">验证</button>
        <button class="primary" data-command="generate">生成程序</button>
      </nav>
      <div class="device">ASCEND 910B3</div>
    </header>
    <main class="workspace">
      <aside class="palette">
        <div class="side-title">数据块</div>
        <button class="tool" data-tool="newtile">＋ 新建数据块</button>
        ${a.map(s=>`<button class="tool ${d==="place"&&O===s.name?"active":""}" data-tile="${c(s.name)}"><b>${c(s.name)}</b><span>${s.rows}×${s.cols} ${c(s.dtype)} · ${Math.round(s.bytes/1024)}KB</span></button>`).join("")}
        <div class="side-title">搬运</div>
        <button class="tool ${d==="mte2"?"active":""}" data-tool="mte2"><b>MTE2</b><span>HBM → UB</span></button>
        <button class="tool ${d==="mte3"?"active":""}" data-tool="mte3"><b>MTE3</b><span>UB → HBM</span></button>
        <div class="side-title">计算</div>
        <button class="tool ${d==="add"?"active":""}" data-tool="add"><b>Vector Add</b><span>UB ×2 → UB</span></button>
        <button class="tool ${d==="muls"?"active":""}" data-tool="muls"><b>Muls</b><span>UB ×1 → UB</span></button>
        <div class="side-spacer"></div>
        <button class="tool ${d==="select"?"active":""}" data-tool="select">选择 / 检查</button>
      </aside>
      <section class="memory-area">
        <div class="memory-top"><h2>硬件内存</h2><span class="muted">点击格子放置或建立路径</span></div>
        <div class="memory-grids">
          ${et("HBM","HBM",f.hbm)}
          ${et("UB","UB",f.ub)}
        </div>
      </section>
      <aside class="inspector">
        <div class="side-title">检查器</div>
        <div class="field"><label>工具</label><div class="value">${gt()}</div></div>
        <div class="field"><label>选中</label><div class="value">${c(t)}</div></div>
        <div class="field"><label>待选</label><div class="value">${c(e)}</div></div>
        <div class="field"><label>Muls 标量</label><input id="scalarInput" type="number" value="${q}" ${d==="muls"?"":"disabled"} /></div>
        <button class="wide" data-command="clearops">清空操作</button>
      </aside>
    </main>
    <div class="bottom-drag" id="bottomDrag"></div>
    <footer class="bottom" id="bottomPanel" style="height:${X}px">
      <div class="tabs">
        <button class="${p==="ops"?"active":""}" data-tab="ops">操作</button>
        <button class="${p==="log"?"active":""}" data-tab="log">日志</button>
        <button class="${p==="code"?"active":""}" data-tab="code">代码</button>
        <button class="${p==="analysis"?"active":""}" data-tab="analysis">代码分析</button>
        <button class="${p==="mlir"?"active":""}" data-tab="mlir">MLIR 示例</button>
      </div>
      <div class="tabbody">${p==="ops"?wt():p==="log"?xt():p==="analysis"?Et():p==="mlir"?Tt():Mt()}</div>
    </footer>
  </div>
  <input id="fileInput" type="file" accept=".json,application/json" hidden />
  `}async function U(e){const t=await y.action(e);f=t,t.ok===!1&&i(t.error||"操作失败",!0),m=[],l()}async function Lt(e){if(e==="newtile"){const t=window.prompt("数据块名称","A")?.trim();if(!t)return;const a=await y.action({action:"create_tile",name:t,dtype:"float",bytes:1024,rows:16,cols:16});if(f=a,a.ok===!1){i(a.error||"新建数据块失败",!0),l();return}d="place",O=t,i(`新建数据块 ${t}`)}else e==="mte2"?d="mte2":e==="mte3"?d="mte3":e==="add"?d="add":e==="muls"?d="muls":d="select";m=[],l()}async function Ut(e){if(e==="retry"){await st();return}if(e==="new"){await U({action:"reset"}),_="",p="ops",i("新建设计"),l();return}if(e==="import"){document.querySelector("#fileInput")?.click();return}if(e==="export"){const t=await y.exportDesign(),a=new Blob([JSON.stringify(t,null,2)],{type:"application/json"}),s=document.createElement("a");s.href=URL.createObjectURL(a),s.download="hardware-studio.json",s.click(),URL.revokeObjectURL(s.href),i("设计已导出"),l();return}if(e==="validate"){const t=await y.validate();t.ok?i("结构验证通过"):t.errors.forEach(a=>i(a,!0)),p="log",l();return}if(e==="generate"){const t=await y.generate();t.ok&&t.code?(_=t.code,p="code",i("代码生成完成")):(t.errors.forEach(a=>i(a,!0)),p="log"),l();return}if(e==="analyze-mlir"){const t=document.querySelector("#mlirExampleSelect"),a=document.querySelector("#mlirNInput");t?.value&&(P=t.value),a?.value&&(k=Number(a.value)||k),J=!0,p="mlir",l();try{h=await y.mlirAnalyze(P,k),h.ok?i(`MLIR 分析完成：${h.example}，N=${h.n}`):i(h.error||"MLIR 分析失败",!0)}catch(s){h={ok:!1,example:P,n:k,error:String(s)},i(String(s),!0)}finally{J=!1,p="mlir",l()}return}if(e==="show-mlir-code"){h?.code&&(_=h.code,p="code",l());return}if(e==="fill-analysis-code"){N=(await y.generate()).code??"";const a=document.querySelector("#analysisCodeInput");a&&(a.value=N),p="analysis",l();return}if(e==="analyze-code"){const t=document.querySelector("#analysisCodeInput"),a=document.querySelector("#analysisNInput");t&&(N=t.value),a&&(j=Number(a.value)||j),V=!0,p="analysis",l();try{x=await y.analyzeCode(N,j),x.ok?i("code analysis done"):i(x.error||"code analysis failed",!0)}catch(s){x={ok:!1,error:String(s)},i(String(s),!0)}finally{V=!1,p="analysis",l()}return}if(e==="load-design"){const t=document.querySelector("#designPathInput");t&&(T=t.value.trim()||T);try{f=await y.loadDesignPath(T),m=[],g=null,i(`已载入设计：${T}`)}catch(a){i(`载入设计失败：${String(a)}`,!0)}l();return}if(e==="export-analysis"){const t={kind:"ascendc-analysis-record",n:j,code:N,swimlane:x?.swimlane??null},a=new Blob([JSON.stringify(t,null,2)],{type:"application/json"}),s=URL.createObjectURL(a),n=document.createElement("a");n.href=s,n.download="analysis-record.json",n.click(),URL.revokeObjectURL(s),i("分析记录已导出");return}e==="clearops"&&(await U({action:"clear_ops"}),i("已清空操作"),l())}function kt(e){return f?(e.grid==="HBM"?f.hbm:f.ub).tiles?.[e.row]?.[e.col]??"":""}async function jt(e){if(g=e,d==="select"){l();return}if(d==="place"){if(!O)return;kt(e)===O?await U({...e,action:"clear_cell"}):await U({...e,action:"place",name:O});return}if(d==="mte2"||d==="mte3"){if(m.length===0){if(d==="mte2"&&e.grid!=="HBM"){i("MTE2 源必须是 HBM",!0),l();return}if(d==="mte3"&&e.grid!=="UB"){i("MTE3 源必须是 UB",!0),l();return}m=[e],l();return}const t=d==="mte2"?"UB":"HBM";if(e.grid!==t){i(`目标必须是 ${t}`,!0),m=[],l();return}const a=m[0];m=[],await U({action:"transfer",engine:d==="mte2"?"MTE2":"MTE3",src:a,dst:e});return}if(d==="add"){if(e.grid!=="UB"){i("Add 输入/输出必须在 UB",!0),l();return}if(m.length<2){m.push(e),l();return}const t=[...m];m=[],await U({action:"compute",op:"Add",inputs:t,dst:e,scalar:q});return}if(d==="muls"){if(e.grid!=="UB"){i("Muls 输入/输出必须在 UB",!0),l();return}if(m.length<1){m.push(e),l();return}const t=[...m];m=[],await U({action:"compute",op:"Muls",inputs:t,dst:e,scalar:q})}}L.addEventListener("click",async e=>{const t=e.target,a=t.closest("[data-tile]");if(a){d="place",O=a.dataset.tile||"",m=[],l();return}const s=t.closest("[data-tool]");if(s){await Lt(s.dataset.tool||"select");return}const n=t.closest("[data-command]");if(n){await Ut(n.dataset.command||"");return}const r=t.closest("[data-tab]");if(r){p=r.dataset.tab||"ops",l();return}const $=t.closest("[data-cell]");if($){const[u,B,v]=($.dataset.cell||"").split(":");if(!u||B===void 0||v===void 0)return;await jt({grid:u,row:Number(B),col:Number(v)})}});L.addEventListener("wheel",e=>{e.target.closest(".swim-wrap")&&(e.preventDefault(),A*=e.deltaY<0?1.2:1/1.2,A=Math.min(64,Math.max(.1,A)),l())},{passive:!1});L.addEventListener("mousedown",e=>{if(!e.target.closest("#bottomDrag"))return;e.preventDefault();const a=e.clientY,s=X,n=$=>{const u=Math.max(120,Math.min(window.innerHeight-150,s+(a-$.clientY)));X=u;const B=document.querySelector("#bottomPanel");B&&(B.style.height=`${u}px`)},r=()=>{window.removeEventListener("mousemove",n),window.removeEventListener("mouseup",r)};window.addEventListener("mousemove",n),window.addEventListener("mouseup",r)});L.addEventListener("change",async e=>{const t=e.target;if(t.id==="scalarInput"){q=Number(t.value)||0;return}if(t.id==="designPathInput"){T=t.value;return}if(t.id==="analysisNInput"){j=Number(t.value)||j;return}if(t.id==="mlirNInput"){k=Number(t.value)||k;return}if(t.id==="mlirExampleSelect"){P=t.value;return}if(!(t.id!=="fileInput"||!t.files?.[0]))try{const a=JSON.parse(await t.files[0].text()),s=await y.importDesign(a);f=s,s.ok===!1?i(s.error||"导入失败",!0):i("设计已导入"),m=[],g=null,l()}catch(a){i(`导入失败：${String(a)}`,!0),p="log",l()}finally{t.value=""}});async function st(){L.innerHTML='<div class="loading">正在连接后端…</div>';let e=null;for(let t=0;t<6;++t)try{f=await y.state();try{f=await y.loadDesignPath(T),m=[],g=null,i(`已载入设计：${T}`)}catch(a){i(`未找到设计文件，使用空设计：${String(a)}`,!0)}try{H=(await y.mlirExamples()).examples??[],!H.some(s=>s.id===P)&&H.length&&(P=H[0].id)}catch(a){i(`MLIR 示例不可用：${String(a)}`,!0)}i("已连接后端"),l();return}catch(a){e=a,await new Promise(s=>setTimeout(s,500))}L.innerHTML=`<div class="loading"><div>无法连接后端</div><div class="muted">${c(String(e))}</div><button class="actions button" data-command="retry">重试</button></div>`}st();
