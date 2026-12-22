import React from "react";
import {AbsoluteFill, staticFile, useCurrentFrame} from "remotion";
import {Audio} from "@remotion/media";
import timing from "./ocean-timing.json";

const ink = "#102d39", paper = "#fff2d5", mint = "#81f4d1", coral = "#ff835f";
const labels: Record<string, [string, string]> = {
  send: ["Chennai, India", "A birthday voice note"],
  map: ["The Indian Ocean", "How does the internet cross the ocean?"],
  radio: ["The first hop", "From voice to data"],
  shore: ["The coast", "Where land meets sea"],
  dive: ["Below the surface", "Down to the seabed"],
  fiber: ["Inside the cable", "A signal made of light"],
  arrival: ["Across the Bay of Bengal", "Back on land"],
  receive: ["Singapore", "One tap to listen"],
};

function Portrait({brother, t}: {brother: boolean; t: number}) {
  const blink = t % 3.8 > 3.66;
  return <g>
    <rect width="480" height="500" fill={brother ? "#abb9a5" : "#efac78"}/>
    <circle cx="350" cy="100" r="72" fill="#ffe6aa"/>
    {[0,1,2,3,4,5,6].map(i => <g key={i} fill={brother ? "#728e85" : "#c88362"}>
      <rect x={i*84-14} y={185-i%3*24} width={68} height="150"/>
      {[0,1,2].map(j => <rect key={j} x={i*84+j*15-4} y={200-i%3*24} width="6" height="16" fill="#ffe4b2"/>)}
    </g>)}
    <path d="M0 320 Q145 274 276 291 T480 244 V500 H0Z" fill={brother ? "#486965" : "#a5634f"}/>
    <g transform={`translate(0 ${Math.sin(t*1.5)*2})`}>
      {!brother && <path d="M136 297 Q101 236 128 185 Q143 128 218 124 Q277 132 290 208 L284 357Z" fill="#30292d"/>}
      <path d="M56 500 Q58 360 158 325 L228 309 Q322 321 362 500Z" fill={brother ? "#335b70" : "#327b72"}/>
      <path d="M182 274 L238 266 L237 324 Q224 358 182 328Z" fill="#a45b42"/>
      <path d="M154 215 Q143 145 211 143 Q269 135 282 210 L294 237 L282 244 Q281 296 244 307 Q194 319 164 268Z" fill="#c88057"/>
      <path d="M144 225 Q119 159 165 130 Q209 99 255 128 Q274 132 286 158 Q257 163 234 159 Q205 196 163 204 L167 235Z" fill="#30292d"/>
      <ellipse cx="163" cy="236" rx="12" ry="17" fill="#bc714f"/>
      {!brother && <circle cx="164" cy="253" r="6" fill="#ffdc76"/>}
      <path d="M246 204 Q258 197 270 203" fill="none" stroke="#402e31" strokeWidth="4" strokeLinecap="round"/>
      <path d={blink ? "M249 215 Q257 218 263 214" : "M250 216 Q256 209 263 214"} fill="none" stroke="#30292d" strokeWidth="3"/>
      {!blink && <circle cx="259" cy="215" r="3" fill="#30292d"/>}
      <path d={brother ? "M254 267 Q267 274 279 260" : "M253 266 Q266 273 278 264"} fill="none" stroke="#784333" strokeWidth="3"/>
      <path d="M267 465 Q291 408 310 347 Q321 323 335 339 Q345 349 334 372 L311 476Z" fill="#c88057"/>
      <g transform="rotate(9 333 316)"><rect x="313" y="267" width="42" height="83" rx="8" fill="#192d37" stroke="#f0c597" strokeWidth="3"/><circle cx="324" cy="280" r="4" fill="#6c8c91"/></g>
    </g>
    <g transform="translate(291 150)"><rect width="142" height="46" rx="23" fill={ink}/>
      <circle cx="21" cy="23" r="5" fill={coral}/>
      {Array.from({length:18}, (_,i)=>{const h=5+17*Math.abs(Math.sin(i*1.4+t*4));return <rect key={i} x={36+i*5} y={23-h/2} width="2.7" height={h} rx="1.3" fill={paper}/>})}
    </g>
  </g>;
}

function MapScene({t}: {t:number}) {
  const points = [[111,167],[143,179],[207,192],[261,202],[292,212],[315,239],[342,270],[369,289],[394,308]];
  const f = Math.min(7.999,t*1.75), i=Math.floor(f), k=f-i;
  const [x,y]=points[i].map((v,j)=>v*(1-k)+points[i+1][j]*k);
  return <g transform="translate(0 30)">
    <rect width="480" height="420" fill="#245260"/>
    <image width="480" height="420" href={staticFile("ocean/coast.svg")}/>
    <path d={'M'+points.map(p=>p.join(',')).join(' L')} fill="none" stroke={coral} strokeWidth="4" strokeDasharray="5 4"/>
    <circle cx={x} cy={y} r="7" fill={paper}/>
    {[[111,167],[394,308]].map(([cx,cy])=><circle key={cx} cx={cx} cy={cy} r="5" stroke={ink} strokeWidth="2" fill={paper}/>)}
    <rect x="34" y="119" width="107" height="32" rx="3" fill={ink}/><text x="44" y="142" fill={paper} fontSize="21">Chennai</text>
    <rect x="302" y="324" width="132" height="32" rx="3" fill={ink}/><text x="312" y="347" fill={paper} fontSize="21">Singapore</text>
    <text x="55" y="290" fill="#a5c9c8" fontFamily="Georgia" fontSize="21" fontStyle="italic">Bay of Bengal</text>
    <text x="32" y="402" fill={paper} fontSize="15">One possible route · schematic</text>
  </g>;
}

function Coast({radio,t}: {radio:boolean;t:number}) {
  return <g>
    <rect width="480" height="500" fill="#f5c18f"/><circle cx="381" cy="90" r="59" fill="#ffe5ac"/>
    <path d="M0 224 Q115 144 191 201 Q289 122 480 204 V500 H0Z" fill="#9fa58c"/>
    <path d="M0 265 Q144 231 300 267 L480 321 V500 H0Z" fill="#315a5b"/>
    <path d="M326 277 Q409 268 480 280 V500 H388Z" fill="#558c96"/>
    <g stroke={ink} strokeWidth="6" fill="none"><path d="M143 260 L167 130 L193 260 M156 199 L185 239 M180 198 L149 240 M156 194 H179"/><circle cx="167" cy="128" r="5" fill={coral}/></g>
    {[1,2,3].map(i=><g key={i} opacity={0.25+0.65*(0.5+0.5*Math.cos(t*4-i))} fill="none" stroke={ink} strokeWidth="3"><path d={`M${167-i*13} ${127-i*10} q${-i*12} ${i*11} 0 ${i*21}`}/></g>)}
    <path d="M219 230 L272 196 L327 230 V287 H219Z" fill="#eee1b6"/><path d="M210 230 L272 189 L335 229" stroke={ink} fill="none" strokeWidth="7"/>
    {[0,1,2].map(i=><rect key={i} x={232+i*26} y="242" width="15" height="22" fill="#355565"/>)}
    <path d="M0 309 L144 309 Q166 309 168 288 L168 271 M168 295 H271 V276 M271 296 Q320 297 349 338 T480 397" fill="none" stroke={mint} strokeWidth="4" strokeDasharray="7 5" strokeDashoffset={-t*24}/>
    <text x="32" y="404" fill={paper} fontSize="22">{radio ? "Wireless access" : "Cable landing station"}</text>
  </g>
}

function Undersea({inside,t}: {inside:boolean;t:number}) {
  return <g>
    <rect width="480" height="500" fill="url(#depth)"/>
    {[0,1,2,3].map(i=><path key={i} d={`M${i*141} 0 l-75 360 130-360z`} fill="#6cc7b1" opacity=".065"/>)}
    {Array.from({length:22},(_,i)=><circle key={i} cx={(i*71)%480} cy={490-((i*61+t*(4+i%5))%490)} r={1+i%3} fill="#b5e3d7" opacity=".38"/>)}
    <path d="M0 371 Q104 316 224 365 T480 319 V500 H0Z" fill="#173b46"/>
    {inside ? <g transform="translate(-20 39) rotate(-13 240 230)">
      <path d="M-25 198 H180 A24 53 0 0 1 180 304 H-25Z" fill="#546a6b"/>
      <ellipse cx="180" cy="251" rx="27" ry="53" fill="#d5a466"/><ellipse cx="180" cy="251" rx="19" ry="40" fill="#3c5155"/>
      <path d="M180 225 H291 Q340 225 375 196 T555 168 M180 252 H331 Q378 252 427 240 T555 238 M180 278 H289 Q347 278 395 305 T555 328" stroke="#b4d8c8" strokeWidth="7" fill="none"/>
      <path d="M180 252 H331 Q378 252 427 240 T555 238" stroke={mint} strokeWidth="11" strokeLinecap="round" fill="none" strokeDasharray="16 340" strokeDashoffset={-t*110}/>
    </g> : <g><path d="M-15 349 Q115 330 211 357 T500 334" stroke="#a6b5ab" strokeWidth="10" fill="none"/><path d="M-15 349 Q115 330 211 357 T500 334" stroke={mint} strokeWidth="3" fill="none" strokeDasharray="10 200" strokeDashoffset={-t*90}/></g>}
    {inside && <g fill={paper}><text x="43" y="104" fontSize="23">Glass fibers</text><path d="M145 101 H245 L320 176" fill="none" stroke={paper} strokeWidth="1.5"/></g>}
  </g>
}

export function OceanShort() {
  const seconds=useCurrentFrame()/24;
  const cue=[...timing.cues].reverse().find(c=>c.start<=seconds) ?? timing.cues[0];
  const scene=cue.scene;
  const t=Math.max(0,seconds-timing.cues.find(c=>c.scene===scene)!.start);
  const [place,title]=labels[scene];
  return <AbsoluteFill style={{background:ink, color:paper,fontFamily:"Arial"}}>
    <Audio src={staticFile("ocean/mix.wav")}/>
    <svg width="100%" height="100%" viewBox="0 0 480 854">
      <defs><linearGradient id="depth" x2="0" y2="1"><stop stopColor="#327885"/><stop offset="1" stopColor="#0a2938"/></linearGradient><clipPath id="panel"><rect width="480" height="464"/></clipPath></defs>
      <g transform="translate(0 165)" clipPath="url(#panel)">
        {scene==="send" || scene==="receive" ? <Portrait brother={scene==="receive"} t={t}/> : scene==="map" || scene==="arrival" ? <MapScene t={t}/> : scene==="shore" || scene==="radio" ? <Coast radio={scene==="radio"} t={t}/> : <Undersea inside={scene==="fiber"} t={t}/>}
      </g>
      <text x="36" y="64" fill={mint} fontWeight="700" letterSpacing="2.1" fontSize="15">{place.toUpperCase()}</text>
      {scene==="map" ? <text x="34" y="110" fontFamily="Georgia" fontSize="37" fill={paper}><tspan>How does the internet</tspan><tspan x="34" dy="39">cross the ocean?</tspan></text> :
      <text x="34" y="123" fontFamily="Georgia" fontSize={scene==="send"?38:36} fill={paper}>{title}</text>}
    </svg>
    {seconds>=cue.start && seconds<=cue.end+0.13 && <div style={{position:"absolute",top:"75.9%",left:"8%",width:"81%",textAlign:"center",fontSize:55,lineHeight:1.22,fontWeight:600,textWrap:"balance"}}>{cue.text}</div>}
  </AbsoluteFill>
}
