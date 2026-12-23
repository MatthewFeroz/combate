# Combate Throw & Ground Flowchart

Complete map of standing clinch entries, throws, escapes, landing damage, ground follow-ups (Stomp, Ground Kick, Side-Control Pin), and ground recoveries.

```mermaid
flowchart TD
    Stand["Standing Neutral (gap <= 0.95 m)"]
    Stand -->|"Grab (Y / LB)"| Clinch["Grip (10F Grappler, 12F Striker). Breakable for 18F, held up to 46F"]

    Clinch -->|"Defender taps Grab in the first 18F, or holds the throw's direction"| Break["Grip Break -> back to Neutral"]
    Clinch -->|"Low (J / A)"| Knee["Clinch Knee (11F). Guard stops it"]
    Clinch -->|"Jab (U / X, Striker)"| Hook["Clinch Hook (12F). Ducking slips it"]
    Clinch -->|"Forward (Grappler)"| Osoto["Osoto-gari -> 48-51 dmg"]
    Clinch -->|"Back (Grappler)"| Sasae["Sasae-tsurikomi-ashi -> 32-36 dmg"]
    Clinch -->|"Down (Grappler)"| Sweep["Foot Sweep -> 23-26 dmg"]
    Clinch -->|"Up (Grappler)"| Trip["Inside Trip -> 22-24 dmg"]

    Sasae --> Down["Opponent Downed on Mat"]
    Sweep --> Down
    Trip --> Down
    Osoto --> Down

    Down -->|"Attacker: Kick (STOMP prompt)"| Stomp["Grounded Stomp onto Downed Opponent (vertical heel stomp)"]
    Down -->|"Attacker: Kick (KICK prompt)"| GroundKick["Sweeping Ground Kick onto Legs/Hip"]
    Down -->|"Attacker: Grab (close)"| Pin["Side-Control Pin"]

    Down -->|"Defender: No input / Guard / Duck"| StayDown["Stays Down on Mat (no auto get-up)"]
    Down -->|"Defender: Press any Dir or Attack"| TechStand["Technical Stand-up"]
    Down -->|"Defender: Double-tap Fwd"| FwdRoll["Forward Shoulder Roll"]
    Down -->|"Defender: Double-tap Back"| BackRoll["Backward Shoulder Roll"]
    Down -->|"Defender: Tap Guard on landing"| Brace["Breakfall Brace (-45% landing dmg)"]

    Pin -->|"Top: Hold Guard + Match Dir"| HoldPin["Maintain Pin Pressure"]
    Pin -->|"Bottom: Hold Sidestep + Tap Grab"| Bridge["Bridge Escape -> Stand / Reset"]
```

## Throw Damage & Frame Summary

| Action | Input | Startup | Typical Damage (no brace) | Follow-up Advantage |
| --- | --- | --- | --- | --- |
| **Grip** | `Grab` | 10F Grappler, 12F Striker | 0 | Opens the choices below. Every choice starts 19F after the grip at the earliest |
| **Foot sweep** *(Grappler)* | `Grip -> Down` | lands 46–47F after the grip | **23–26** | Fast ground entry (Stomp / Ground Kick / Pin) |
| **Inside trip** *(Grappler)* | `Grip -> Up` | lands 53–54F after the grip | **22–24** | Tight top position for Stomp or Side-Control Pin |
| **Sasae** *(Grappler)* | `Grip -> Back` | lands 58–59F after the grip | **32–36** | Throws past your hip into immediate ground follow-up |
| **Osoto-gari** *(Grappler)* | `Grip -> Forward` or `Kick` | lands 70F after the grip | **48–51** | Major outer reap onto the back; opens Stomp or Pin |
| **Clinch knee** | `Grip -> Low` | 11F | **31–38** Grappler, **60–63** Striker | Standing guard stops it |
| **Clinch hook** *(Striker)* | `Grip -> Jab` | 12F | **17–19** | Ducking slips it |
| **Grounded Stomp** | `Kick` over a downed foe while the prompt says STOMP | 21F | **30–71** ribs, **10–26** thigh | Lifts the knee and drives the heel into the nearest part of the trunk. The prompt appears when one step reaches it. Rolling away or rising escapes it |
| **Side-Control Pin** | `Grab` close over downed foe | Instant entry | Pressure / Stamina drain | Top control; defender must bridge out |
| **Grounded Stay-Down** | Defender holds nothing / `Guard` / `Duck` | — | Stays down until input | Press any direction/attack to stand up, or double-tap Left/Right to shoulder-roll |
