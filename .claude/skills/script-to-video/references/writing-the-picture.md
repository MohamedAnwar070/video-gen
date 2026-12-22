# Writing the picture

`source/film.cpp` includes `kit.hpp` and defines one function:

```cpp
void paint(const Kit&k,int frame,float t,vector<V>&px); // t in seconds, linear light, k.W * k.H pixels
```

The kit handles threads, edge smoothing, bloom, colour, grain and output. Start from the starter scene or `episodes/the-flame-that-reached-the-horizon/source/film.cpp`, which has a room with refracting glass, a sea with rocks and a boat, light shafts and drawn rays. It is an older single file with the kit built in.

## In the kit

- `Cam c; c.aim(W,H,eye,target,horizontalDegrees); c.ray(x,y); c.scan(point)` for the camera.
- `k.sample(px,&depth,[&](float x,float y,float&z){return colour;})` runs one ray per pixel and adds more only at edges.
- `capsule, cylY, ell, smin` for shapes. `fbm, noise, noise3, fbm3` for texture. `ss(a,b,t)` is a smooth 0 to 1 ramp and handles all timing.
- `reflect, refract, fresnel, hex(0xrrggbb)` for light and colour.

## Working method

1. Put every story time in one place, such as `const float LOCK[]`, and use the same numbers in `bed.py` and `film.json`.
2. Choose the shot from `t`. Give each shot its own camera, and move it slowly.
3. Everything that looks lit should come from one real light, with shadows. That is what makes a scene feel solid.
4. Run `./film stills NAME` often. It takes seconds. Open `work/stills.png` and ask: can I tell what matters within one second? Is the main subject behind the caption? Is something hidden behind something else?
5. The tool prints seconds per still. Stills are half size, so a full frame takes up to four times as long. Multiply by the frame count before you commit. If the total is over two hours, simplify distant objects, bound expensive shapes, or march fog at a quarter of the size.

## Common faults

- **Scene washed out by haze:** the camera is inside the light beam. View the beam from the side.
- **Sparkling water or thin lines:** fade the fine ripples with distance.
- **Holes or streaks in shapes:** the distance function is too optimistic. Multiply it by 0.7.
- **Light arrives too early in the story:** check every highlight term, not only the main one.
- **A new shape makes everything slow:** return a cheap bounding distance when the ray is far away.
