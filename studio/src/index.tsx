import React from "react";
import {AbsoluteFill, Composition, interpolate, registerRoot, useCurrentFrame} from "remotion";
import {OceanShort} from "./OceanShort";
import timing from "./ocean-timing.json";

// A short motion study for checking the local render pipeline.
const OceanSignal = () => {
  const x = interpolate(useCurrentFrame(), [0, 47], [0, 100]);
  return (
    <AbsoluteFill style={{background: "#071e30", justifyContent: "center", padding: 96, color: "#ecfaf9", fontFamily: "Arial"}}>
      <h1 style={{fontSize: 88, lineHeight: 1.05}}>How Does the Internet Cross the Ocean?</h1>
      <div style={{position: "relative", height: 8, background: "#368799"}}>
        <div style={{position: "absolute", left: x + "%", top: -10, width: 28, height: 28, borderRadius: "50%", background: "#a5ffea"}} />
      </div>
    </AbsoluteFill>
  );
};

registerRoot(() => <>
  <Composition id="OceanShort" component={OceanShort} width={1080} height={1920} fps={24} durationInFrames={timing.frames}/>
  <Composition id="OceanSignal" component={OceanSignal} width={1080} height={1920} fps={24} durationInFrames={48} />
</>);
