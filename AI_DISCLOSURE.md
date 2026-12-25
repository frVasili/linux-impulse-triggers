# AI disclosure

This project was developed through a human-directed investigation with
substantial assistance from OpenAI Codex and, for later work, Anthropic's
Claude through Claude Code.

AI tools assisted with:

- inspecting current Linux, SDL, Wine/Proton, Steam, and controller paths;
- reading and comparing relevant upstream source code;
- designing and writing the SDL diagnostic programs;
- preparing the narrowly scoped udev installation and removal scripts;
- interpreting diagnostic logs and organizing the pipeline analysis; and
- drafting and editing the public documentation.

The GameSir G7 Pro work (December 2026) was done with Claude Code. Claude wrote
`src/g7-pulse.c`, the optional trigger booster and its tests in
`extras/trigger-boost/`, and the related documentation, ran the software checks,
and started the motor pulses that the project owner then judged by hand.

The human project owner:

- chose the objective and controlled the scope of the investigation;
- approved system changes and external publication;
- ran the game and interactive hardware tests;
- switched the GameSir controller into Xbox mode and installed its udev rule;
- physically confirmed which of the four controller motors vibrated, on both
  controllers; and
- confirmed genuine independent trigger feedback during gameplay.

API return values alone were not treated as proof of physical behavior. Claims
marked as confirmed are based on source inspection and logs together with human
physical testing. Expected or unverified compatibility is labeled separately.

AI-generated code and analysis can contain mistakes. Users and contributors
should review the source, understand commands before running them, keep
permission rules narrowly scoped, and independently verify results on their own
hardware.

This disclosure does not imply endorsement by or affiliation with OpenAI,
Anthropic, Microsoft, Xbox, 8BitDo, GameSir, Deadband, Valve, SDL, Wine, Proton,
Arch Linux, or CachyOS.
