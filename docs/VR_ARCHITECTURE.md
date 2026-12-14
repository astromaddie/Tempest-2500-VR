# Tempest 2500 on Steam Frame

## Frame protocol

I start with the runtime's two FOVs and eye poses. View resets the origin and yaw. The cartridge, pad and 44.1 kHz mixer advance on one worker at 60 Hz. The worker feeds exactly that PCM to the VLM and prepares a complete scene. OpenXR predicted display time schedules ticks. The renderer takes the latest finished scene, projects it from each eye, waits for GL completion, releases both images and submits a projection layer. Repeated pictures still track the current pose.

Loss of focus suspends ticks and flushes queued sound. Audio starts again with three ticks of PCM. The cartridge's Pause input remains separate. A long stall is capped at six catch-up ticks per display frame. The probe counts skipped ticks, empty audio queues and missed predicted display periods separately from SteamVR's compositor counters.

## Steering

I keep the web's near vertices before clipping and the projected claw centre on the same picture as the rest of the game. I intersect the right controller's aim ray with the rim and pick the nearest segment. Open tracks stop at their ends. On a loop I take the shorter route. Camera movement alone can't select another lane.

I measure the sweep on a plane 1.65 m in front of the tracking origin. A 14 mm sweep engages steering and 7 mm updates it. I allow 86 cm of leeway to pick up the rim. Once the laser is on there’s no outer cutoff for forward pointing. A loop keeps the last lane as the ray crosses the centre. An open web uses the closest projected segment, even high above or below it.

I feed a velocity into the original claw controls. I raised the pointer speed limit from 0.375 to 0.9375 lanes per movement unit. The stick keeps the original speed. I limit a seam crossing to the first lane on the other side because the cartridge only carries the fractional part across. Pad input, pause and recentering release the pointer. I hold the last valid hand pose for up to 65 ms during brief tracking gaps. The laser goes from the current hand pose to the centre of the selected opening. I save both ends of each divider when the game projects it. The lip lights up and the glow tapers down the first part of that lane. Both eyes use the same four corners, including while the claw is still moving. The test option `T25_HAND=1` supplies a scripted ray only during captures and probes.

## Draw inventory

| Source | Treatment |
|---|---|
| Vector connections and segmented lines | During play I use the original near and edge clips and interpolate reciprocal depth along the clipped segment. |
| Web transitions | I keep the web vertices before clipping and follow each divider around the viewer as the rim passes. I fade the trailing end behind you. The VLM stays on through the flight and I use the game's signed spacing for the three extra star samples. |
| Warp flash | I take the background colour straight from scanout and draw it behind the score. It keeps its original brightness ahead and falls off to 8% behind you. |
| Lanes and solid models | Triangles use the web's two projection divisors or the object's original divisor. The draw list retains the cartridge's order. |
| Expanded pixels, shots, bursts, stars and tunnel arcs | Shots stay in their lanes. I tilt the explosion rings, twist pickup particles around their path and keep the stars' positions before clipping. |
| Bonus floor and feedback | Contiguous ground strips share boundary depth. A full-page feedback write replaces the prior geometry and keeps its colour on a distant layer. |
| Score and status | I draw remaining 2D pixels last at 1.32 m during spatial play. Ordinary menus stay at 1.65 m. |
| Visualiser | Alpha and epsilon keep the source depth before division. Each generator gets its own depth. The echoes move out towards the surrounding canvas with each pass through the feedback buffer. The shared feedback picture wraps at 8 m. |

The game still writes every original raster pixel and issues the same blits. Each bitmap page has a parallel list and a colour mask. The object processor resolves contiguous scanline ranges and offsets. It omits a pixel from the foreground only if its replacement still owns the final colour. Degenerate triangles and primitives without usable depths keep their original raster fallback. Depth is compressed for comfort. The central camera preserves screen coordinates. The HUD never feeds back into cartridge memory.

The VLM keeps its ordinary canvas, FFT and feedback intact. I match surviving writes against the displayed screen and remove their pixels from the far copy only. The original mirrors and repeated dots inherit the source depth. Every ten game ticks I sample bright regions and particle bursts. I keep ten samples in flight, so new traces can cross the web and pass the viewer while the original pattern continues on the enclosure. At tick 1320 the host test found 256 source stars, 521 strokes between the HUD and eye and 1011 past the eye. Each preset change happens once on the simulation thread.

A ring explosion starts its own 54 sparks when the cartridge first displays the page. They follow independent paths around the viewer. I reuse the outgoing web's rim for the sweep into the next wave. Both effects advance with the game clock.

## How I tested it

I compared flat and stereo runs with the same inputs. The host test compares scene changes, cycle counts and audio sample counts, then checks the PCM hashes. It also exercises the pointer across lane seams and the flight between waves.
