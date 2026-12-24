# Instructions for coding agents

Read [HANDOFF.md](HANDOFF.md) first. It has the project state, setup, hardware facts, known traps and open work.

- Edit sources in `music-instrument/`, `firmware-apps/` and `display-lab/`. Everything under `infineon-psoc-edge-e84-ai-kit/workspace/` is generated.
- Never flash a kit whose factory firmware has not been backed up. The original firmware is not published anywhere.
- Select kits by full KitProg3 serial. COM port numbers change.
- Never commit Infineon source, factory backups, built firmware or kit serials.
- Say what you tested on hardware, what you only built, and what you did not check.
- Update HANDOFF.md when the state or the open work changes.

For work inside the kit folder, also follow [its AGENTS.md](infineon-psoc-edge-e84-ai-kit/AGENTS.md).
