# Combate Throw & Ground Flowchart

Complete map of standing clinch entries, throws, escapes, landing damage, ground follow-ups (Stomp, Ground Kick, Side-Control Pin), and ground recoveries.

```mermaid
flowchart TD
    Stand["Standing Neutral (gap <= 0.85 m)"]
    Stand -->|"Grab (Y / LB)"| Clinch["Clinch Grip (10F startup, 18F choice window)"]
    Stand -->|"Back + Grab"| Sasae["Sasae-tsurikomi-ashi (14F) -> ~34-42 dmg"]
    Stand -->|"Fwd + Grab"| Sweep["Foot Sweep (11F) -> ~25-30 dmg"]

    Clinch -->|"Defender taps Grab early"| Break["Clinch Break -> back to Neutral"]
    Clinch -->|"Low (J / X)"| Knee["Clinch Short Knee (11F)"]
    Clinch -->|"Grab (Y / LB)"| Trip["Inside Trip (11F) -> ~28-34 dmg"]
    Clinch -->|"Cross (I / Y, Grappler only)"| Shoulder["Shoulder Throw (Seoi-nage) -> ~48-56 dmg"]

    Sasae --> Down["Opponent Downed on Mat"]
    Sweep --> Down
    Trip --> Down
    Shoulder --> Down

    Down -->|"Attacker: Kick (< 1.05 m)"| Stomp["Grounded Stomp onto Torso/Ribs (~34-42 dmg)"]
    Down -->|"Attacker: Kick (1.05 m+)"| GroundKick["Sweeping Ground Kick onto Legs/Hip"]
    Down -->|"Attacker: Grab (close)"| Pin["Side-Control Pin"]

    Down -->|"Defender: Tap Dir / Neutral"| TechStand["Technical Stand-up"]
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
| **Shoulder throw** *(Grappler)* | `Clinch -> Cross` | Clinch follow | **48–56** | Highest-impact slam; opens Stomp or Pin |
| **Grounded Stomp** | `Kick` close (`< 1.05 m`) over downed foe | 21F | **34–42** | Heavy downward torso/ribs follow-up |
| **Side-Control Pin** | `Grab` close over downed foe | Instant entry | Pressure / Stamina drain | Top control; defender must bridge out |
