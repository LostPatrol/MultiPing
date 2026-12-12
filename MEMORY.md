<!-- Preserve the current packaging and multiplayer compatibility contract. -->
# Multi-Ping maintenance notes

`scripts/Build-Pak.ps1` builds a client observer by default. `-HostSharing` adds listen-server retention. Both variants ship the same `/Game/MultiPing` package paths and must remain mutually exclusive. UE 4.27.2 C++ is used during authoring only. Keep the cooked registry limited to `InitCave` and `WBP_Ping`.

- `PingHistory.inl` observes live laser markers by actor identity and retries unresolved owners. Track each pawn's serial separately from its visible rows. The guest may report zero native lifespan on a visible marker, so use local game time for age and expiry.
- `PingSpheres.inl` captures the current marker's mesh layers before replacement. Reveal them locally only after the original disappears. `PingView.inl` updates the hit offset and projects the label.
- Since v0.2.1 the local mission actor carries the tag `MultiPing.History`. Its first mesh layer for each local copy uses the native marker's object name as a component tag. Tactical Ping Wheel v0.2.0 follows this layer after the native actor is replaced. Keep the layer's lifetime tied to the history row and look up names only within the same world.
- Host sharing clears only the matching pointer's weak `ActiveMarker` slot when the server has multiple players. Retained actors remain stock replicated markers. Keep single-player orders intact. Other mods should identify markers by `GetCharacter()` and creation time.
- On Windows Steam build `27284476`, a guest with no mod loader saw three native spheres from one host. Recheck that behavior after game updates, especially changes to `ActiveMarker`, `LookAtActor` or material layers. Rapid placements can disappear between scans and late joiners lack a complete sequence.
