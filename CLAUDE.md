# CLAUDE.md - The Simpsons Game Development Guide

## Build & Test Commands
- Build game: TBD (Check project docs for specific build commands)
- Build shaders: TBD (Look for shader compilation scripts)
- Run tests: TBD (Look for test framework in codebase)

## Code Style Guidelines
- **Comments**: Use descriptive header comments for shaders and functions explaining inputs, outputs, and calculations
- **Shader Style**: Organize shaders with clear section markers using semicolon comment blocks (;-------)
- **Variable Naming**: Use descriptive names indicating purpose (position, normal, blend weight)
- **Math Operations**: Group related math operations with descriptive comments
- **Constants**: Document constant registers with clear descriptions of their purpose
- **Magic Numbers**: Avoid hard-coded magic numbers, use constants with descriptive names
- **Whitespace**: Use consistent spacing and blank lines to separate logical code sections
- **Register Usage**: Document register allocation and purpose in header comments

## Repository Structure
- Game code is in `/code` directory
- Graphics shaders are in `/libs/pure3d/pddi/dx8/vsh` directory
- DirectX 8 vertex/pixel shaders use .vsh/.psh extensions