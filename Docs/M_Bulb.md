# M_Bulb — glowing bulb material for the power system

Task for Claude Code in Rider (editor open, unreal-mcp connected). Do it in the editor through
MCP tools, never by editing `.uasset` files. Don't launch or close the editor.

## Why

`ULampComponent` (`Source/HorrorTemplate/Power/`) makes a bulb glow and flicker with its light by
scaling a **scalar material parameter named exactly `EmissiveStrength`**. At BeginPlay it checks every
material slot of the lamp actor's meshes with `GetScalarParameterValue("EmissiveStrength")`. Where the
parameter exists it creates a dynamic material instance and later sets
`EmissiveStrength = default value × brightness` (0 when the lamp is off, random while flickering).
Without that parameter the bulb mesh stays as it is (lit or unlit forever).

## 1. Create the material

- Name **`M_Bulb`**. Put it next to the imported lamp meshes: find `SM_Lamp_Bulb` in the Content
  Browser and use its folder, or a `Materials` subfolder if the project already has one there.
- Material Domain Surface, Blend Mode **Opaque**, Shading Model **Default Lit**, Two Sided off.
- Nodes:
  - `BaseColor` ← Vector Parameter **`GlassColor`**, default (0.85, 0.82, 0.75). This is what an
    unlit bulb looks like: dull, slightly warm white glass.
  - `Roughness` ← Scalar Parameter **`Roughness`**, default 0.25.
  - `Metallic` ← constant 0.
  - `Emissive Color` ← **Multiply**( Vector Parameter **`EmissiveColor`** default (1.0, 0.78, 0.5),
    Scalar Parameter **`EmissiveStrength`** default **15** ).
- Check the parameter name **`EmissiveStrength`**: exact spelling and case, no spaces. The C++ code
  looks it up by name.
- Save and compile. Fix any compile errors before you go on.

## 2. Assign it

- Open the static mesh **`SM_Lamp_Bulb`**. It has two slots, from the glTF materials
  `M_Lamp_Bulb` (glass) and `M_Lamp_BulbBase` (metal screw base).
- Put **`M_Bulb`** in the **glass slot** (`M_Lamp_Bulb`, normally slot 0). Leave the base slot alone.
- Save the mesh. Every lamp Blueprint that uses this mesh now gets the material. If `BP_Lamp`
  overrides the bulb component's materials, set the override to `M_Bulb` too.

## 3. Check `BP_Lamp` (report, change nothing without asking)

Read `BP_Lamp` (or whatever the lamp Blueprint with a `Lamp` component is called) and report:

- root `SM_Lamp_Pendant`, and a bulb component with `SM_Lamp_Bulb` at relative location 0;
- the bulb component has **Cast Shadow off** (the point light sits inside the bulb, so a shadow-casting
  bulb would block its own light);
- a Point Light at relative Z = **-69**, Mobility **Movable** or Stationary (Static lights can't be
  switched off at runtime);
- a **Lamp** component; its `Circuit` and `Emissive Parameter Name` (must stay `EmissiveStrength`).

List anything that differs and ask before you change it.

## 4. Tell the user

- the asset path of `M_Bulb`;
- that it is on `SM_Lamp_Bulb`'s glass slot;
- the `BP_Lamp` check results.

Tuning: brighter or dimmer glow → `EmissiveStrength` default value in `M_Bulb` (the lamp uses that
default as "fully on"). Colour → `EmissiveColor`. Bloom in the post process makes it read as a lit bulb.
