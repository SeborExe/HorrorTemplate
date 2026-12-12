# Stalker sounds and threat music: editor setup

Task for Claude Code in Rider. The editor is open, unreal-mcp is connected and the C++ is built.
- Work through MCP tools. Don't change C++.
- `Config/*.ini`: only the **Project Settings → Game → Horror Template** page (approved).
- Don't launch or close the editor.
- **Don't download or import anything from the internet.** Use only sounds already in the project.
- If something doesn't match, stop and report.

## What the C++ gives you (read the headers first)

- `AI/Public/HorrorThreatMusic.h` - `UHorrorThreatMusicSubsystem` (world): tension loop and chase loop driven by
  the stalkers, plus a chase sting. Settings: Project Settings → Game → Horror Template → **Threat Music**.
  BP: Get HorrorThreatMusicSubsystem → Set Threat Music Enabled.
- `AI/Public/StalkerSoundComponent.h` - component **Sounds** on every `AStalkerCharacter`, with:
  - footsteps by distance walked;
  - a breathing loop, louder when alert or chasing;
  - random voices for Calm / Alert / Chase;
  - an optional shared Attenuation.
- `AStalkerCharacter`: new **Chase Music** (this stalker's own chase loop) and **Post Load Grace Time** (3 s).
  The stalker is saved now (SaveKit, no setup needed).

## 1. Find the sounds

List the sound assets in `/Game` (Sound Wave, Sound Cue, MetaSound Source) with names / folders that fit, and
report what you found for each role:

| Role | Looks like | Loop |
|---|---|---|
| Tension music | drone, ambience, dark pad | yes |
| Chase music | chase, action, intense, percussion | yes |
| Chase sting | sting, hit, impact, scream (short) | no |
| Stalker footstep | heavy step, footstep (not the player's own set if it is very light) | no |
| Stalker breathing | breath, breathing, heavy breath | yes |
| Calm voices | hum, mutter, groan | no |
| Alert voices | sniff, grunt, growl (short) | no |
| Chase voices | growl, scream, roar | no |

If a role has nothing that fits, leave it empty. Don't use the player's own breathing or heartbeat sounds.
Report the missing roles at the end.

## 2. Asset settings (only for the sounds you use)

- Loops (tension, chase, breathing): **Looping** on (Sound Wave: Looping; Sound Cue: a Looping node or the
  wave's Looping). Check before setting.
- Sound Class:
  - tension music, chase music and the sting → `SC_Music`;
  - footstep, breathing and voices → `SC_Effects`.
  If an asset already has a class from `Docs/Menu_Setup.md`, keep it unless it is wrong for this role.

## 3. Attenuation `/Game/Audio/ATT_Stalker`

Sound Attenuation asset:
- Attenuation Function Natural Sound;
- Inner Radius 200, Falloff Distance 2500;
- Spatialization on;
- **Enable Occlusion** on, Occlusion Trace Channel Visibility, Occlusion Low Pass Filter Frequency 1500,
  Occlusion Volume Attenuation 0.5, Occlusion Interpolation Time 0.3.

Through a wall it sounds muffled and quieter, but you can still tell where it is.

## 4. Project Settings → Game → Horror Template → Threat Music

- Tension Music, Chase Music, Chase Sting: from step 1.
- Leave the times at their defaults: Tension Range 2000, Tension Fade In 2 / Out 3, Chase Fade In 0.3,
  Chase Linger Time 4, Chase Fade Out 3.

## 5. The stalker Blueprint(s)

On each stalker Blueprint (the ones placed in `Lvl_StalkerTest`, and the one `Spawn Stalker` uses):

**Sounds** component:
- Attenuation = `ATT_Stalker`;
- Footstep Sound;
- Breathing Sound;
- Calm Voices, Alert Voices, Chase Voices: 1-4 each.

Leave the volumes, intervals and Footstep Stride (70) at their defaults.

Also:
- **Chase Start Sound** (3D at the stalker when a chase starts): a short scream or growl if there is one,
  different from the 2D Chase Sting.
- **Chase Music**: leave empty (the project default).
- If the Blueprint's event graph plays chase music itself on State Changed (an earlier workaround), report it.
  Don't remove it without asking the user: it would play twice.

Compile and save. Report what was set where, and the missing roles.

## Test (the user, in PIE, `Lvl_StalkerTest`)

1. Walk near the stalker while it patrols:
   - footsteps, breathing and a mutter now and then;
   - quieter and muffled through a wall.
2. Make a noise near it → it comes to check → the tension loop fades in (only within ~20 m).
3. Let it see you → sting + chase music. Hide / run away: the music keeps playing ~4 s after it loses you, then
   fades out. Tension comes back while it searches nearby.
4. Get caught: the music cuts out quickly, the jumpscare plays alone.
5. **Save:** with the stalker patrolling, console `Horror.Save`. Let it move on, start a chase, then
   `Horror.Load`:
   - it stands where it was at the save and walks its route on;
   - no chase or music right after the load;
   - for 3 s it doesn't react even if it looks straight at you.
6. A stalker hidden with Deactivate (hide) before the save stays hidden after `Horror.Load`.
   A stalker from **Spawn Stalker** is there again after the load, and doesn't appear twice.
