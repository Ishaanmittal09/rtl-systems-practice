# rtl-systems-practice

Daily hands-on fundamentals practice across **Verilog**, **SystemVerilog**, **Embedded C**, **Python**, and **Rust** — built from scratch in small, self-verified exercises to sharpen core RTL and systems programming fluency.

## Tracks

| Folder | Focus | Toolchain |
| :--- | :--- | :--- |
| `verilog/` | Synthesizable RTL basics (combinational, sequential, FSMs, counters, FIFOs) | `iverilog -g2001 -Wall` |
| `systemverilog/` | Modern SV RTL & verification (`logic`, `always_ff`/`always_comb`, enums, self-checking testbenches) | `iverilog -g2012 -Wall` |
| `c/` | Embedded C fundamentals (`stdint.h`, bit manipulation, pointers, structs, state machines) | `gcc -std=c11 -Wall -Wextra -Werror` |
| `python/` | Core Python fundamentals, data structures, and hardware/test scripting | `python3` / `pytest` |
| `rust/` | Rust from basics (ownership, borrowing, enums, error handling, systems patterns) | `rustc` / `cargo` |

## Daily Log

| Day | Date | Track | Exercise |
| :--- | :--- | :--- | :--- |
| — | 2026-12-24 | Setup | Repository initialized with 5 practice tracks |
| — | 2026-12-24 | Verilog | Imported baseline combinational & sequential modules from `Verilog_Basic` for iterative bug fixes and testbenches |
| 1 | 2026-12-30 | C | Fixed-width types, qualifiers & MMIO, fixed-point & LUTs, low-power event loop, memory layout & static pool |

## License

Licensed under the [MIT License](LICENSE).
