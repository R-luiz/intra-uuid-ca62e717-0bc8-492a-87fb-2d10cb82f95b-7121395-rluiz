# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

KFS-1 (Kernel From Scratch) is a 32-bit x86 kernel built from scratch as an educational project. It targets legacy x86 (i386) architecture, running freestanding without any standard library, and boots via GRUB/Multiboot.

## Build & Run Commands

```bash
# Build kernel binary
make

# Build bootable ISO
make iso

# Run in QEMU (auto-selects KVM if available via scripts/run.sh)
make run

# Run kernel binary directly (no ISO)
make run-kernel

# Run with KVM acceleration
make run-kvm

# Debug with GDB (GDB server on port 1234)
make debug

# Verify binary/ISO integrity
make check

# Clean build artifacts
make clean      # object files only
make fclean     # all generated files
make re         # full rebuild
```

**Toolchain requirements:** GCC (i686-elf or system cross-compiler), NASM, GNU LD, QEMU, GRUB (for ISO creation)

## Architecture Overview

### Boot Flow
1. GRUB loads `build/kernel.bin` at 1MB (0x100000) per `linker.ld`
2. `src/boot/boot.asm` — `_start` sets up GDT, 16KB stack, jumps to `kernel_main()`
3. `src/kernel/kernel.c` — `kernel_main()` initializes all subsystems then halts in an interrupt-driven loop

### Initialization Order in `kernel_main()`
VGA → PIC (remaps IRQs to vectors 32–47) → IDT (256 entries) → keyboard → mouse → VTTY → `sti` → `hlt` loop

### Interrupt Architecture
- `src/boot/interrupts.asm` — ISR/IRQ stubs (save registers, call C handlers, restore)
- `src/kernel/idt.c` — IDT setup (ISRs 0–31 for CPU exceptions, IRQs 32–47 for hardware)
- `src/kernel/pic.c` — Dual 8259A PIC initialization and EOI management
- `src/kernel/isr.c` — C-level `isr_handler()` / `irq_handler()`; routes IRQ1→keyboard, IRQ12→mouse; Alt+F1–F4 switches virtual terminals

### Key Subsystems
| Subsystem | Files | Notes |
|-----------|-------|-------|
| VGA text mode | `src/drivers/vga.c` | 80×25, direct 0xB8000 access, hardware cursor |
| Keyboard | `src/drivers/keyboard.c` | Scancode→ASCII, shift/caps/ctrl/alt, 256-entry circular buffer |
| Mouse | `src/drivers/mouse.c` | PS/2, wheel scroll, button states, 64-entry buffer |
| Virtual terminals | `src/kernel/vtty.c` | 4 terminals, 200-line scrollback, Alt+F1–F4 to switch |
| Kernel output | `src/kernel/kernel.c` | `printk()` supports `%s %c %d %u %x %X %p %%` |
| String/memory lib | `src/lib/string.c` | All functions prefixed `k_` (e.g., `k_memset`, `k_strlen`) |

### Memory Layout (`linker.ld`)
- Kernel loads at 1MB base address
- Sections in order: `.multiboot` (4K aligned) → `.text` → `.rodata` → `.data` → `.bss`
- `_kernel_end` symbol marks end of kernel image

### Custom Types (`src/include/types.h`)
Fixed-width types (`uint8_t`, `uint32_t`, etc.) and GCC attributes (`PACKED`, `ALIGNED(x)`, `NORETURN`, `UNUSED`) are defined here — do not include `<stdint.h>` or `<stdbool.h>`.

## Compiler Flags & Constraints
- **Freestanding:** `-ffreestanding -fno-builtin -nostdlib` — no standard library calls
- **Strict warnings as errors:** `-Wall -Wextra -Werror -Wshadow -Wpointer-arith -Wwrite-strings` (and more)
- **No stack protection or PIC** (embedded constraints)
- **Target:** `-m32 -march=i386`
- Use `volatile` for all hardware register/memory access (VGA buffer, I/O ports)

## Kernel Panic
`KERNEL_PANIC(msg)` macro (in `src/kernel/kernel.h`) calls `kernel_panic()` which displays a red-screen halt with file/line info. `KERNEL_ASSERT(cond, msg)` triggers panic on false condition.


### 1. Plan Mode Default
- Enter plan mode for ANY non-trivial task (3+ steps or architectural decisions)
- If something goes sideways, STOP and re-plan immediately — don't keep pushing
- Use plan mode for verification steps, not just building
- Write detailed specs upfront to reduce ambiguity

### 2. Subagent Strategy
- Use subagents liberally to keep main context window clean
- Offload research, exploration, and parallel analysis to subagents
- For complex problems, throw more compute at it via subagents
- One task per subagent for focused execution

### 3. Self-Improvement Loop
- After ANY correction from the user: update `tasks/lessons. md` with the pattern
- Write rules for yourself that prevent the same mistake
- Ruthlessly iterate on these lessons until mistake rate drops
- Review lessons at session start for relevant project

### 4. Verification Before Done
- Never mark a task complete without proving it works
- Diff behavior between main and your changes when relevant
- Ask yourself: "Would a staff engineer approve this?"
- Run tests, check logs, demonstrate correctness

### 5. Demand Elegance (Balanced)
- For non-trivial changes: pause and ask "is there a more elegant way?"
- If a fix feels hacky: "Knowing everything I know now, implement the elegant solution"
- Skip this for simple, obvious fixes — don't over-engineer
- Challenge your own work before presenting it

### 6. Autonomous Bug Fixing
- When given a bug report: just fix it. Don't ask for hand-holding
- Point at logs, errors, failing tests — then resolve them
- Zero context switching required from the user
- Go fix failing CI tests without being told how

## Task Management

1. **Plan First**: Write plan to `tasks/todo.md` with checkable items  
2. **Verify Plan**: Check in before starting implementation  
3. **Track Progress**: Mark items complete as you go  
4. **Explain Changes**: High-level summary at each step  
5. **Document Results**: Add review section to `tasks/todo. md`  
6. **Capture Lessons**: Update `tasks/lessons. md` after corrections  

## Core Principles

- **Simplicity First**: Make every change as simple as possible. Impact minimal code.
- **No Laziness**: Find root causes. No temporary fixes. Senior developer standards.