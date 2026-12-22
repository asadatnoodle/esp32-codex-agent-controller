# The agent’s design language

**The circle is the agent.** From across a desk, you should be able to tell whether it can keep working or needs you. Up close, a tap tells you which chat is waiting and what it wants to do.

## The dial is the face

The face has two white eyes on a dark circle. Black is the default. A change in gaze, tilt or eyelid height gives the agent its expression. A thin ring follows the circumference, leaving the space between and above the eyes clear. The project name, request count and action labels appear after a tap.

The duration of the light matters. A request keeps pulsing because someone still needs to act. A completed job gets one glow and a smile, then the face settles. While awake and idle, the unlit rim leaves only the occasional blink. A sleeping dial uses a faint neutral glow when there is no live status.

## Seven reactions

These loops show the approved design. The firmware and Mac app compile the same [expressions](src/eyes.h) and [ring palette and timing](src/ring.h). The loops illustrate each state. [Watch the complete tour](docs/reactions/tour.gif).

| Preview | What happened | What you see |
| --- | --- | --- |
| <img src="docs/reactions/idle.gif" width="136" alt="Upright eyes drift and blink against black"> | **Idle**<br>No current activity | The eyes look around and blink. The rim stays dark. |
| <img src="docs/reactions/thinking.gif" width="136" alt="Uneven eyes tilt as a lilac ring slowly brightens and dims"> | **Thinking**<br>Codex is considering the next step | A curious tilt accompanies a slow lilac pulse every 5.1 seconds. |
| <img src="docs/reactions/working.gif" width="136" alt="Focused eyes look up and to the side inside a blue ring"> | **Working**<br>A tool is running | The gaze shifts off center. The blue ring pulses every 3.1 seconds. |
| <img src="docs/reactions/needs-you.gif" width="136" alt="Two round, still eyes with a repeating amber pulse"> | **Needs you**<br>A chat needs a reply or permission | Both eyes open wide and hold still. Amber pulses every 3.8 seconds until the queue clears. Tap to review the request. |
| <img src="docs/reactions/blocked.gif" width="136" alt="One eye narrows as the coral ring pulses twice"> | **Blocked**<br>Codex reports an error | One eye narrows. Two quick coral pulses are followed by a pause. Check the affected chat for the error. |
| <img src="docs/reactions/finished.gif" width="136" alt="Smiling eyes and a single light green glow that fades to black"> | **Finished**<br>A turn completed | The eyes smile. A single light green glow fades over about three seconds. The face returns to the current activity. |
| <img src="docs/reactions/stopped.gif" width="136" alt="Lowered eyelids with a silver ring fading away"> | **Stopped**<br>A turn was interrupted | The eyelids lower and the silver ring fades over about two seconds. There is no completion smile. |

The GIFs repeat for comparison. Finished and Stopped play once per event. A completion means Codex finished a turn. Check the result in the chat to see whether tests passed or a change shipped.

## When several chats are active

The dial shows one expression at a time. A waiting request takes priority over an error, followed by tool use and thinking. A brief completion smile can interrupt ordinary work. It never covers a request or an error.

For example, if one chat is running tests and a second asks for permission, the face switches from blue to amber. A third chat finishing leaves the amber ring in place. Once you answer the request, the dial returns to blue if the tests are still running.

The [amber comparison](docs/amber-pulse.gif) shows how the design communicates queue size. Only the number of chats waiting for input changes the brightness. The dial makes no judgment about urgency or risk.

| Waiting chats | Peak color level | Behavior |
| --- | --- | --- |
| 0 | Off | Amber fades out over 550 ms. |
| 1 | 56% | A soft pulse signals the first request. |
| 2 | 78% | The rim brightens without changing pace. |
| 3 or more | 100% | Brightness stays capped. Tap for the exact count. |

These percentages describe the programmed color values. Perceived brightness depends on the panel and ambient light. The ring has a 3 px core with a faint inward glow. Changes in queue size preserve the 3.8-second rhythm.

## From a glance to a decision

Tap the eyes to open the first waiting request or, when the queue is empty, the active list. Swipe up for all agents or left for recent chats. Swipe down when nothing is waiting to preview an expression. Opening a request leaves the decision to a separate, labeled action. A new request leaves the one you are reading in place.

On the dial, hold the eyes for one second with an empty queue to compare the three brightness levels. Tap to stop early. A real request interrupts the preview. The preview never creates a chat or sends a Mac action.

The [offline simulator](simulator/watch.html) uses the firmware’s C++ layout, glyphs and hit testing with sample chats. It has no USB access. The physical dial has a round 240 × 240 display and no Digital Crown, so touch handles navigation and decisions.

## Physical reactions on the dial

The ESP32 adds a brief expression on top of the current chat state. Only the eyes change. A blue rim still means work is in progress, even when the eyes turn red after a shake. The Mac app and notch continue showing the chat state. The [0.3.0 Mac installer](docs/mac/README.md#update-an-existing-dial) bundles this firmware. [Watch all four motion and touch GIFs](README.md#how-the-dial-reacts).

| On the home screen | What to expect |
| --- | --- |
| Leave the dial still for 15 seconds | The eyelids droop, then the eyes fade away over about two seconds. A live ring keeps its color. At idle, a faint neutral rim breathes. |
| Lift it or tap once while asleep | The eyes widen and blink. A wake tap stays on the face. Tap again to open the queue or agent list. A new request also wakes the face. |
| Tilt it and set it back down | The gaze counterbalances the tilt, then compresses briefly as the dial settles flat or returns to its resting angle. |
| Shake it from side to side | A few alternating movements make the eyes wobble. Continued shaking turns them red for about two seconds. Keep slack in the USB cable. |
| Stroke left, right, then left without lifting | The eyes lean into the touch, then two pink hearts beat twice. Either starting direction works. A single swipe keeps its navigation action. |

The [motion sensor driver](src/qmi8658.h) shares the touch controller’s I²C bus. The [reaction logic](src/reactions.h) processes samples on the dial. Visual sleep keeps the display and sensors running. Motion and petting cannot approve, deny or open a chat.

## Face color

Choose Black, Graphite, Midnight, Plum, Pine or Merlot in the Mac app’s Settings. The choice changes the circle behind the eyes. The black notch surround, white eyes and status colors stay fixed. The Mac remembers the selection and sends the palette index to the paired dial each time it connects. The dial keeps the color in memory until power is lost.

The rim has a thin bright core and a softer glow just inside it. The core stays legible even at the quiet part of a recurring pulse. The glow conveys relative intensity. The contrast test in `tests/dial.cpp` checks the darkest recurring core and the peaks of one-shot reactions against all six backgrounds after conversion to RGB565. Fades intentionally end at zero.

## The MacBook face

The matte black face extends the camera housing to the right, keeping space for app menus. **Split across camera** puts the main face on the left and active chats on the right. A click expands the chat picker. Choose a chat and click its detail to open it in Codex. The main companion uses native Liquid Glass.

The faces follow the same activity and timing rules. Independent animation clocks mean blinks and pulse peaks can differ slightly. Reduce Motion steadies the Mac eyes and the repeating rings. The Mac keeps following Codex when the USB cable is disconnected. Displays without a camera cutout use the menu bar control.

## Eye movement and attribution

The seven poses follow Noodle Duo’s `AgentCharacter` at `48d34f3c9`. Welcoming, curious, focused and happy expressions use subtle gaze drift and a 180 ms blink. Review, concerned and resting hold still. The spherical eye projection and pose parameters adapt Bloub by Jérémy Perret under its [MIT license](licenses/bloub-MIT.txt).

## Design decisions

| Apple guidance | How it applies to the dial |
| --- | --- |
| [Designing for watchOS](https://developer.apple.com/design/human-interface-guidelines/designing-for-watchos/) | A tap shows active work. Requests for input come first. An incoming change leaves the selected chat open while it remains available. |
| [Lists and tables](https://developer.apple.com/design/human-interface-guidelines/lists-and-tables) | Tap a row to see the project, task and progress. Vertical swipes scroll lists and move between details. The right arc shows position. |
| [Gestures](https://developer.apple.com/design/human-interface-guidelines/gestures) | A right swipe or the upper-left chevron goes back. A drag cannot open a Mac chat. |
| [Buttons](https://developer.apple.com/design/human-interface-guidelines/buttons) | The header switches filters. Open on Mac requests a handoff. Only an eligible live permission hook adds Allow once and Deny. |
| [Typography](https://developer.apple.com/design/human-interface-guidelines/typography) | Labels accompany color. Rows follow the curved display. Long titles and summaries can truncate. |

## Physical size and limits

Apple lists 44 × 44 pt as the default watchOS control size and 28 × 28 pt as the minimum. Its suggested default and minimum type sizes are 16 pt and 12 pt. These are Apple platform points. This display uses pixels at about 188 pixels per inch. The dial uses 44–60 px high touch regions at their centers, about 5.9–8.1 mm, and 14, 16, 19 and 26 px type. These are starting values to test on the glass. They do not establish watchOS conformance.

The preview draws basic shapes in a browser and adds short transitions with reduced-motion support. Hardware uses TFT_eSPI, with touch feedback and direct redraws. The preview cannot validate physical finger accuracy, display latency, viewing angles or the Mac handoff.

## Round display spacing

All screen layouts share the control frames in `src/layout.h`. Keep the entire painted circle or capsule within 108 px of the center, leaving 12 px to the rim. This is a dial design choice. The thin scroll indicator sits in the outer margin and has no touch action. Rows are 44 px tall with 6 px of black space between them. The narrow bottom row follows the curve. The header circles are 36 px across with 44 px touch targets. The filter menu includes the waiting count.

The layout tests in `tests/dial.cpp` check rounded corners against the safe radius and every control's painted pixels against the hit map. They also check the margin, gaps, empty lists and absent controls. Run `make test` and rebuild the offline simulator with `python3 simulator/watch/build.py` after a layout change.

## Usability checks

1. Swipe up from the eyes and choose an active agent. Verify the project and activity against Codex on the Mac.
2. When multiple agents are working, open the count menu and scroll to a project. Only its active agents should appear.
3. Review Needs you. An empty list should say All clear. Return to All agents.
4. Change the activity of another chat while reading a detail and confirm the selected chat stays put.
5. Drag off Open on Mac. Nothing should open. A deliberate tap requests the selected chat.
6. Stop the bridge and confirm the device clears private labels.
