# A watch-sized Codex controller

The first question at a glance is **who needs me?** The second is **what would happen if I tapped?** The overview answers the first. The request answers the second. The physical dial has a circular 240 × 240 display and no Digital Crown, so touch carries both navigation and decisions.

[Try the local preview](simulator/watch.html). It uses the firmware’s C++ layout, glyphs, navigation, sample tasks and hit testing. It runs offline with a simulated Mac and no USB access.

## The dial is the face

The entire screen is the face. Tap to open the first waiting request or the active list. Swipe up for all agents. Swipe left for recent chats or down to preview an expression. The eyes follow local Codex Desktop events. When disconnected, the browser explains how to reconnect. Sample agents are confined to the offline simulator.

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
