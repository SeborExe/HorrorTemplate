# VHS / old-TV post-process effect (Fears to Fathom look)

Goal: make the whole game image look like it is played back from a VHS tape on an
old TV — low resolution, soft, chroma bleeding, scanlines, tape noise, line jitter,
a glitch band rolling down the screen, washed-out warm colours, vignette.

The look is split into two layers:

1. **Built-in Post Process Volume settings** (no asset work) — grain, chromatic
   aberration, vignette, bloom, colour grading.
2. **One post-process material `M_PP_VHS`** — pixelation, line jitter, glitch band,
   RGB channel offset, scanlines, tape noise, rolling bar, optional CRT curvature.
   Two `Custom` (HLSL) nodes do the maths; the scene is sampled with ordinary
   `SceneTexture` nodes, so no engine-internal shader functions are needed.

`Docs/VHS_preview.png` is a CPU simulation of exactly this maths with the default
values below (plus a rough stand-in for the volume settings).

---

## Before you start (Claude Code)

- Hard rule 1: confirm in the UE 5.8 engine source / editor the exact names used
  here before relying on them — `UMaterialExpressionCustom` (inputs, `OutputType`),
  `UMaterialExpressionSceneTexture` (`SceneTextureId`, `bFiltered`),
  the `BlendableLocation` enum value for "after tonemapping", and the Post Process
  Volume property names in section 4. Adapt if 5.8 names differ; report what you
  changed.
- This is a larger editor change: show the plan in a few lines, wait for OK, remind
  the user to commit first.
- Do not touch `Config/*.ini` (nothing here needs it).

## 1. Assets

| Asset | Path |
|---|---|
| `M_PP_VHS` (Material) | `/Game/Materials/PostProcess/M_PP_VHS` |
| `MI_PP_VHS` (Material Instance of it) | `/Game/Materials/PostProcess/MI_PP_VHS` |

Same folder as the existing `M_PP_Outline` / `MI_PP_Outline`.

## 2. Material settings (`M_PP_VHS`)

- Material Domain: **Post Process**
- Blendable Location: **after tonemapping** (`BL_SceneColorAfterTonemapping` or the
  5.8 equivalent). It must run *after* `M_PP_Outline` (which is before tonemapping)
  so the outline gets the VHS treatment too.
- Output goes to **Emissive Color** only.

### Parameters

| Name | Type | Default | Meaning |
|---|---|---|---|
| `PixelHeight` | Scalar | 360 | virtual vertical resolution; 0 = no pixelation |
| `JitterAmount` | Scalar | 1.5 | per-line horizontal jitter, in virtual pixels |
| `BandStrength` | Scalar | 6 | horizontal tear inside the rolling glitch band, virtual pixels |
| `Curvature` | Scalar | 0 | CRT barrel distortion (try 0.1–0.2); >0 also blacks out the area outside the curved screen |
| `ChromaShift` | Scalar | 0.0012 | R/B channel offset, in screen UV |
| `ScanlineIntensity` | Scalar | 0.12 | darkening of scanlines |
| `NoiseIntensity` | Scalar | 0.04 | animated tape noise |
| `RollBarIntensity` | Scalar | 0.03 | brightness of the slow bar rolling up the screen |

Stronger preset (for scares / damaged tape): PixelHeight 270, JitterAmount 2.5,
BandStrength 12, ChromaShift 0.002, ScanlineIntensity 0.18, NoiseIntensity 0.06.

### Graph

```
TexCoord[0] ────────────────────────────────┐ (UV)
SceneTexture[PostProcessInput0].Size ───────┤ (Size)
Time ───────────────────────────────────────┤ (GameTime)
PixelHeight, JitterAmount, BandStrength, ───┤
Curvature                                   ▼
                                   [Custom A: VHS_UV]  → DistUV (float2)

AppendVector(ChromaShift, 0)  → ShiftUV (float2)

DistUV + ShiftUV → SceneTexture[PostProcessInput0, Filtered].UVs → Color → Mask(R) ─┐
DistUV           → SceneTexture[PostProcessInput0, Filtered].UVs → Color → Mask(G) ─┼→ Append → Append → Color (float3)
DistUV − ShiftUV → SceneTexture[PostProcessInput0, Filtered].UVs → Color → Mask(B) ─┘

Color, TexCoord[0] (UV), DistUV, Size, Time (GameTime), PixelHeight, Curvature,
ScanlineIntensity, NoiseIntensity, RollBarIntensity
                                   → [Custom B: VHS_Post] (float3) → Emissive Color
```

- The `Size` input can come from any of the `PostProcessInput0` SceneTexture nodes
  (its `Size` output = buffer size in pixels).
- `TexCoord[0]` is the same screen UV source `M_PP_Outline` uses (works there).
- The three colour samples use `Filtered = true` (soft look).
- The time input is named `GameTime` (not `Time`) to avoid any clash with engine
  shader names; feed it from the `Time` expression.

### Custom node A — `VHS_UV`

Output type: **Float 2**. Inputs (names must match exactly):
`UV`, `Size`, `GameTime`, `PixelHeight`, `JitterAmount`, `BandStrength`, `Curvature`.

```hlsl
// Distorted + pixelated screen UV for a VHS look.
float2 uv = UV;

// optional CRT barrel curvature
float2 cc = uv - 0.5;
uv = 0.5 + cc * (1.0 + Curvature * dot(cc, cc));

// virtual low resolution, keeping the screen aspect ratio
float ResY = PixelHeight > 0.0 ? PixelHeight : Size.y;
float ResX = ResY * (Size.x / max(Size.y, 1.0));

// per-line horizontal jitter, re-rolled ~12x per second
float row   = floor(uv.y * ResY);
float tstep = fmod(floor(GameTime * 12.0), 257.0);
float n = frac(sin(row * 12.9898 + tstep * 78.233) * 43758.5453);
float offset = (n - 0.5) * JitterAmount / ResX;

// slow tracking wobble
offset += sin(uv.y * 30.0 + GameTime * 2.0) * 0.15 * JitterAmount / ResX;

// glitch band rolling down the screen
float bandY = frac(GameTime * 0.07);
float band  = 1.0 - smoothstep(0.0, 0.03, abs(uv.y - bandY));
float nb = frac(sin(row * 39.346 + (tstep + 7.0) * 11.135) * 43758.5453);
offset += band * (nb - 0.5) * BandStrength / ResX;

uv.x += offset;

// snap to the virtual pixel grid
if (PixelHeight > 0.0)
{
    float2 res = float2(ResX, ResY);
    uv = (floor(uv * res) + 0.5) / res;
}
return uv;
```

### Custom node B — `VHS_Post`

Output type: **Float 3**. Inputs (names must match exactly):
`Color`, `UV`, `DistUV`, `Size`, `GameTime`, `PixelHeight`, `Curvature`,
`ScanlineIntensity`, `NoiseIntensity`, `RollBarIntensity`.

```hlsl
// Scanlines, tape noise, rolling bar, optional CRT mask.
float3 c = Color;
float ResY = PixelHeight > 0.0 ? PixelHeight : Size.y;

// scanlines at the virtual resolution
float scan = 0.5 + 0.5 * cos(DistUV.y * ResY * 6.2831853);
c *= 1.0 - ScanlineIntensity * scan;

// animated noise, cells 2 px wide (tape-like horizontal streak)
float2 nuv = floor(UV * Size / float2(2.0, 1.0));
float tt = fmod(floor(GameTime * 30.0), 251.0) * 17.0;
float n = frac(sin((nuv.x + tt) * 12.9898 + (nuv.y + tt) * 78.233) * 43758.5453);
c += (n - 0.5) * NoiseIntensity;

// soft bright bar rolling up the screen
float bar = frac(UV.y + GameTime * 0.05);
c += RollBarIntensity * smoothstep(0.0, 0.08, bar) * (1.0 - smoothstep(0.08, 0.16, bar));

// black outside the curved screen (only when curvature is used)
if (Curvature > 0.0)
{
    float2 inside = step(0.0, DistUV) * step(DistUV, 1.0);
    c *= inside.x * inside.y;
}
return saturate(c);
```

The `fmod(..., 257/251)` wraps keep the `sin()` arguments small so the noise does
not degrade after a long play session.

## 3. Level setup

- Add `MI_PP_VHS` to the **existing** unbound Post Process Volume in
  `Lvl_FirstPerson` (the one holding `MI_PP_Outline`): Post Process Materials →
  add a second array element → Asset Reference → `MI_PP_VHS`. Weight 1.
- Do not create a second volume.

## 4. Built-in Post Process Volume settings (same volume)

Starting values — tune by eye. Verify the property names in 5.8.

| Setting | Value |
|---|---|
| Film Grain → Intensity | 0.2 |
| Lens → Chromatic Aberration (Scene Fringe) Intensity | 1.0 |
| Lens → Vignette Intensity | 0.6 |
| Bloom → Intensity | 0.8 |
| Color Grading → Global → Saturation | 0.8 (all channels) |
| Color Grading → Global → Contrast | 0.9 |
| Color Grading → Global → Gain | R 1.05, G 1.0, B 0.9 (warm) |
| Color Grading → Global → Offset | 0.01 (slightly lifted blacks) |
| Motion Blur → Amount | 0 |

## 5. Done when

- Material compiles with no errors; `MI_PP_VHS` exposes all 8 parameters.
- In PIE the image shows: soft low-res picture, slight colour fringing, faint
  scanlines, moving noise, occasional row jitter and a tear band rolling down.
- The item outline still appears (and is VHS-processed).
- List the assets created/changed and the final parameter values.

## Later (optional)

Drive `NoiseIntensity` / `BandStrength` / `JitterAmount` from a Material Parameter
Collection `MPC_VHS` so gameplay (monster nearby, damage, cutscenes) can intensify
the distortion at runtime.
