# Fear → VHS post process (wiring `UFearComponent` into `M_PP_VHS`)

Goal: the more scared the player is, the worse the "tape" gets: stronger jitter,
tearing, colour fringing, noise and pixelation, plus two fear-only effects: a slow
wavy **warp** (dizziness) and a **ghost double image** (blur / unfocused eyes).
At fear 0 the image must look exactly as it does today.

The fear value comes from C++: `UFearComponent` (on the player pawn) writes its
current fear (0..1) into a Material Parameter Collection scalar every time it changes
(`FearParameterCollection` + `FearParameterName`, default name `Fear`). This spec
creates that collection, reads it in `M_PP_VHS` and assigns it on the pawn.

Builds on `Docs/VHS_PostProcess.md` (the existing VHS material, its parameters and
its two Custom nodes `VHS_UV` / `VHS_Post`). Read that first.

---

## Before you start (Claude Code)

- **Prerequisite:** the game module with `UFearComponent` (`Player/FearComponent.h`)
  is built and the editor runs it — `BP_HorrorPlayerPawn` shows a **Fear** component.
  If not, stop and tell the user to build first.
- Hard rule 1: confirm in the UE 5.8 source / editor the names used here before
  relying on them — `UMaterialParameterCollection` (scalar parameter list, default
  value), `UMaterialExpressionCollectionParameter` (`Collection`, `ParameterName`),
  `UMaterialExpressionCustom` (adding an input), `UMaterialExpressionIf`,
  `UMaterialExpressionPower`, `UMaterialExpressionLinearInterpolate`. Adapt if 5.8
  differs and report what you changed.
- This is a larger editor change (one new asset, a material graph edit, a Blueprint
  default): show the plan in a few lines, wait for OK, remind the user to commit first.
- Find the real asset paths first. `CLAUDE.md` says the post process materials live in
  `/Game/Blueprints/Materials/` (the older VHS spec said `/Game/Materials/PostProcess/`
  — trust what the Content Browser shows). Put the new collection next to `M_PP_VHS`.
- Do not touch `Config/*.ini` (nothing here needs it). Do not edit `.uasset` files
  other than through the editor.

## 1. Material Parameter Collection

| Asset | Where |
|---|---|
| `MPC_Horror` (Material Parameter Collection) | same folder as `M_PP_VHS` |

Scalar parameters:

| Name | Default | Meaning |
|---|---|---|
| `Fear` | 0 | player fear 0..1, written at runtime by `UFearComponent` |

Keep the default at 0 (the game starts calm). The collection is named generically so
later runtime values (e.g. power-out flicker) can go in it too.

## 2. `M_PP_VHS` changes

### New material parameters

All live in the material so `MI_PP_VHS` can tune them. Group them under a `Fear`
parameter group.

| Name | Type | Default | Meaning |
|---|---|---|---|
| `FearInfluence` | Scalar | 1 | master switch / multiplier for every fear effect; 0 = fear does nothing |
| `FearCurve` | Scalar | 1.5 | exponent on fear, >1 keeps low fear subtle |
| `FearPixelHeight` | Scalar | 240 | `PixelHeight` at full fear (lower = blockier) |
| `FearJitterAmount` | Scalar | 4 | `JitterAmount` at full fear |
| `FearBandStrength` | Scalar | 16 | `BandStrength` at full fear |
| `FearChromaShift` | Scalar | 0.004 | `ChromaShift` at full fear |
| `FearScanlineIntensity` | Scalar | 0.2 | `ScanlineIntensity` at full fear |
| `FearNoiseIntensity` | Scalar | 0.1 | `NoiseIntensity` at full fear |
| `FearWarp` | Scalar | 0.003 | wavy UV warp amplitude at full fear, in screen UV |
| `FearGhostOffset` | Scalar | 0.012 | horizontal offset of the ghost image at full fear, screen UV |
| `FearGhostStrength` | Scalar | 0.35 | how much the ghost image is blended in at full fear |

`RollBarIntensity` and `Curvature` are not affected by fear.

### Fear value `F`

```
CollectionParameter(MPC_Horror, Fear) → Power(Base = Fear, Exp = FearCurve)
                                      → Multiply(FearInfluence) → Saturate → F
```

### Effective parameters

Everywhere the graph today feeds one of these parameters into a Custom node or into
the chroma `AppendVector`, feed the effective value instead:

| Parameter | Effective value |
|---|---|
| `JitterAmount` | `Lerp(JitterAmount, FearJitterAmount, F)` |
| `BandStrength` | `Lerp(BandStrength, FearBandStrength, F)` |
| `ChromaShift` | `Lerp(ChromaShift, FearChromaShift, F)` |
| `ScanlineIntensity` | `Lerp(ScanlineIntensity, FearScanlineIntensity, F)` |
| `NoiseIntensity` | `Lerp(NoiseIntensity, FearNoiseIntensity, F)` |
| `PixelHeight` | `If(PixelHeight > 0, Lerp(PixelHeight, FearPixelHeight, F), 0)` — pixelation turned off (0) must stay off |

`PixelHeight` goes into **both** Custom nodes (`VHS_UV` and `VHS_Post`); use the same
effective value for both, or the scanlines won't line up with the pixel grid.

### Warp (Custom node A `VHS_UV`)

Add one input to `VHS_UV`, named exactly `Warp` (last in the list), fed with
`Multiply(F, FearWarp)`. Insert this just **before** the `// snap to the virtual pixel
grid` block:

```hlsl
// fear: slow wavy warp, rows drift sideways (Warp = 0 when calm)
uv.x += sin(uv.y * 9.0 + GameTime * 2.3) * Warp;
uv.y += sin(uv.x * 6.0 + GameTime * 1.7) * Warp * 0.5;
```

Nothing else in the HLSL changes.

### Ghost double image (before Custom node B `VHS_Post`)

One more `SceneTexture` node, same settings as the three colour samples
(`PostProcessInput0`, Filtered = true):

```
GhostUV = DistUV + AppendVector( Sin(Time * 1.7) * FearGhostOffset * F , 0 )
GhostColor = SceneTexture[PostProcessInput0, Filtered](UV = GhostUV).Color.rgb

Color (the float3 built from the R/G/B samples)
   → Lerp(A = Color, B = GhostColor, Alpha = F * FearGhostStrength)
   → the `Color` input of VHS_Post
```

Use the same `Time` expression the Custom nodes use. At `F = 0` both the offset and
the blend are 0, so the result is identical to today's image.

### Graph overview

```
MPC_Horror.Fear ─ Power(FearCurve) ─ ×FearInfluence ─ Saturate ─► F

F ─┬─ Lerp params (Jitter, Band, Chroma, Scanline, Noise, PixelHeight via If) ─► Custom A / Custom B / chroma Append
   ├─ ×FearWarp ─► Custom A input `Warp`
   └─ ghost offset + ghost blend ─► Lerp(Color, GhostColor) ─► Custom B input `Color`
```

## 3. Material instance

- `MI_PP_VHS` keeps working: new parameters take the parent defaults. Do not override
  them in the instance unless the user asks.

## 4. Assign the collection on the player

- `BP_HorrorPlayerPawn` → component **Fear** → `Fear Parameter Collection` =
  `MPC_Horror`. `Fear Parameter Name` stays `Fear`.
- Compile and save the Blueprint.

## 5. Check

1. Material compiles with no errors; `MI_PP_VHS` lists the 11 new parameters.
2. Preview in the editor: temporarily set `MPC_Horror` → `Fear` default to **1**. The
   viewport should show the strong version (blockier, heavy jitter / tearing, strong
   fringing, wavy warp, ghost image). Then set it **back to 0** and confirm the image is
   unchanged from before this work. Leave it at 0.
3. PIE: in the Level Blueprint or via a jumpscare, `Get Player Fear → Add Fear (1.0)` —
   the effect should rise fast and fade over a few seconds together with the
   vignette / grain from the Fear component's own post process.
4. List the assets created / changed (paths) and the final parameter values.

## 6. Fear vignette — tunnel vision (added after the first pass)

The engine vignette (`Lens → Vignette Intensity`, also driven by the Fear component's
post process) tops out at 1 and stays a soft darkening of the corners — too weak for
panic. Add a material vignette in `M_PP_VHS` that closes in from the edges with fear.
At fear 0 it must be off (`VignetteStrength` default 0), so the calm image is unchanged.

### New parameters (group `Fear`, except the first three in a `Vignette` group)

| Name | Type | Default | Meaning |
|---|---|---|---|
| `VignetteStrength` | Scalar | 0 | darkness of the material vignette when calm (0 = off; the volume's engine vignette stays) |
| `VignetteRadius` | Scalar | 0.75 | distance from the screen centre where darkening starts when calm (aspect corrected, 0.5 = half the screen height) |
| `VignetteSoftness` | Scalar | 0.45 | width of the fade from clear to dark |
| `FearVignetteStrength` | Scalar | 0.95 | darkness at full fear (1 = black edges) |
| `FearVignetteRadius` | Scalar | 0.32 | start radius at full fear (smaller = tighter tunnel) |
| `FearVignettePulse` | Scalar | 0.03 | radius pulse at full fear, like a heartbeat (0 = steady) |

Effective values: `Lerp(VignetteStrength, FearVignetteStrength, F)`,
`Lerp(VignetteRadius, FearVignetteRadius, F)`, `FearVignettePulse × F`.

### `VHS_Post` (Custom node B)

Add three inputs, names exactly `VigStrength`, `VigRadius`, `VigPulse` (the effective
values above; `VignetteSoftness` goes in as a fourth input `VigSoftness`). Insert just
**before** the `// black outside the curved screen` block:

```hlsl
// vignette closing in with fear; aspect corrected so it is round, not oval
float2 vd = (UV - 0.5) * float2(Size.x / max(Size.y, 1.0), 1.0);
float beat = pow(abs(sin(GameTime * 3.6)), 8.0);          // short pulse, ~1.15 beats per second
float vr = VigRadius - VigPulse * beat;
float vig = smoothstep(vr, vr + max(VigSoftness, 0.01), length(vd));
c *= 1.0 - saturate(VigStrength) * vig;
```

### Check

- Fear 0: image identical to before (with `VignetteStrength` 0).
- `MPC_Horror` → `Fear` = 1 (temporarily): black edges close in to roughly a third of
  the screen width around the centre, pulsing slightly. Set it back to 0.

## Tuning notes for the user

- Too strong overall → lower `FearInfluence` (e.g. 0.6) in `MI_PP_VHS`.
- Effects kick in too early → raise `FearCurve` (2–3).
- Nauseating warp → lower `FearWarp` or set it to 0.
- Grain / desaturation and the soft engine vignette come from the Fear component itself
  (`Fear Post Process` on the pawn). The strong tunnel vision is the material vignette
  (section 6): tighter → lower `FearVignetteRadius`, darker → raise `FearVignetteStrength`,
  a permanent light vignette when calm → `VignetteStrength` 0.2–0.4.
