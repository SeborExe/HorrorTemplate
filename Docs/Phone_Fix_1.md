# Phone — fix 1: readable screen, visible selection, arrows don't walk

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is already
built. Do everything in the editor through MCP tools and never edit `.uasset` files directly. Don't
launch or close the editor, and don't change C++. Follows `Docs/Phone_Setup.md`.

## What changed in C++

- `AHorrorPhone` has **`ScreenBrightness`** (default 1, Class Defaults → Phone) and `SetScreenBrightness(float)`:
  it multiplies the screen through the widget component's Tint Color And Opacity.
- `UHorrorPhoneComponent::UsePose` default moved farther from the face: (38, 0, -6), pitch -8. If the `Phone`
  component in `BP_MainHorrorPlayerController` overrides Use Pose, reset it to the parent default and report.

## 1. Screen material that ignores the camera's exposure

The screen is unlit, so in a dark room the auto exposure blows it out to white.
- Duplicate the engine material **`/Engine/EngineMaterials/Widget3DPassThrough_Opaque_OneSided`** to
  **`/Game/UI/Phone/M_PhoneScreen`** (show Engine Content in the Content Browser to find it).
- In `M_PhoneScreen`, take whatever goes into **Emissive Color** (call it C) and rebuild the input as:
  C → **EyeAdaptationInverse** (`Light Value` = C, `Alpha` = constant 1) → **Multiply** by a scalar parameter
  **`ScreenBrightness`** (default 0.6) → Emissive Color.
  Keep the texture parameter (`SlateUI`) and `TintColorAndOpacity` exactly as they are: the widget component sets them.
- `BP_Phone` → `Screen` component → Rendering → **Materials → Element 0 = `M_PhoneScreen`**.
- Report the final emissive chain.

## 2. WBP_Phone: calmer wallpaper, clear selection

- Add an `Image` **`WallpaperDim`** right above `Wallpaper` (fill, black, alpha 0.35).
- `WBP_PhoneAppIcon` → `Highlight` border: Brush Draw As **Rounded Box**, corner radius 22, outline width 4,
  outline colour white. `SetSelected(true)`: fill black alpha 0.45 + outline alpha 1 + render scale 1.1 on the
  whole icon; `SetSelected(false)`: fill alpha 0, outline alpha 0, scale 1.
- `NameText` shadow: offset (1, 1), colour black alpha 0.8.
- Set the designer preview size by hand if the tools can't: Desired on Screen → Custom 540 × 960 (only affects the
  editor preview; report if it's still not set).

## 3. Arrows must not move the player

The arrow keys are also mapped to `IA_Move` in `IMC_Default`, so navigating the phone walks.
- Remove **Up, Down, Left, Right** from `IA_Move` in `IMC_Default` (WASD stays). Keep them on `IA_PhoneNavigate`.
- Report every other action in `IMC_Default` that uses the arrow keys or the mouse wheel.

## 4. Test in PIE (report)

1. In the dark test room and in a lit room the screen looks the same and readable (icons, text, wallpaper colours).
   If it's still too bright / dark, change `ScreenBrightness` in `M_PhoneScreen` and report the value.
2. The selected app is obvious at a glance.
3. Arrows move only the highlight, the player stays still; WASD walks slowly.
4. The phone sits lower and smaller than before (about half the screen height).

## 5. Report

Assets changed, the material chain, the IMC change, test results, anything that didn't match.
