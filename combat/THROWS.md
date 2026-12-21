# Combate Throw & Ground Flowchart

Complete map of standing clinch entries, throws, escapes, landing damage, ground follow-ups (Stomp, Ground Kick, Side-Control Pin), and ground recoveries.

```mermaid
flowchart TD
    Stand["Standing Neutral (gap <= 0.85 m)"]
    Stand -->|"Grab (Y / LB)"| Clinch["Clinch Grip (10F startup, 18F choice window)"]
    Stand -->|"Back + Grab"| Sasae["Sasae-tsurikomi-ashi (14F) -> ~34-42 dmg"]
    Stand -->|"Fwd + Grab"| Sweep["Foot Sweep (11F) -> ~25-30 dmg"]
    Stand -->|"Grab + Cross, or Down + Grab (Grappler)"| Osoto["Osoto-gari (Major Outer Reap) -> ~47 dmg"]

    Clinch -->|"Defender taps Grab early"| Break["Clinch Break -> back to Neutral"]
    Clinch -->|"Low (J / X)"| Knee["Clinch Short Knee (11F)"]
    Clinch -->|"Grab (Y / LB)"| Trip["Inside Trip (11F) -> ~28-34 dmg"]
    Clinch -->|"Cross (I / Y, Grappler)"| Osoto

    Sasae --> Down["Opponent Downed on Mat"]
    Sweep --> Down
    Trip --> Down
    Osoto --> Down

    Down -->|"Attacker: Kick (< 1.25 m)"| Stomp["Grounded Stomp onto Downed Opponent (vertical heel stomp)"]
    Down -->|"Attacker: Kick (1.25 m+)"| GroundKick["Sweeping Ground Kick onto Legs/Hip"]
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
| **Clinch** | `Grab` | 10F | 0 (grip entry) | Opens Short Knee, Inside Trip, Shoulder Throw |
| **Foot sweep** | `Fwd + Grab` | 11F | **25–30** | Fast ground entry (Stomp / Ground Kick / Pin) |
| **Inside trip** | `Clinch -> Grab` | 11F | **28–34** | Tight top position for Stomp or Side-Control Pin |
| **Sasae** | `Back + Grab` | 14F | **34–42** | Throws past your hip into immediate ground follow-up |
| **Osoto-gari** *(Grappler)* | `Grab + Cross` or `Down + Grab` (standing), or `Clinch -> Cross` | Clean 37F reap | **49** | Goh-inspired major outer leg reap slam; opens Stomp or Pin |
| **Grounded Stomp** | `Kick` close (`< 1.25 m`) over downed foe | 21F | **Heavy vertical stomp (1.55×)** | Square-hip vertical heel stomp; hits ribs/torso when close |
| **Side-Control Pin** | `Grab` close over downed foe | Instant entry | Pressure / Stamina drain | Top control; defender must bridge out |
| **Grounded Stay-Down** | Defender holds nothing / `Guard` / `Duck` | — | Stays down until input | Press any direction/attack to stand up, or double-tap Left/Right to shoulder-roll |
