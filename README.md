# timer

A small terminal timer written in C with ncurses. It can count up (stopwatch) or count down, and shows the time in large digits.

## Features

- Count up or count down
- Interactive menu when run with no arguments
- Large block-digit display (works in any terminal, no UTF-8 needed)
- Pause, resume and reset
- Blinking alert and terminal beep when a countdown finishes
- Falls back to plain text if the terminal is too small

## Requirements

- A C compiler (gcc or clang)
- ncurses development headers

Install the headers:

```
# Debian / Ubuntu / Kali
sudo apt install libncurses-dev

# Fedora
sudo dnf install ncurses-devel

# Arch
sudo pacman -S ncurses

# Alpine
apk add ncurses-dev
```

## Build

```
gcc -Wall -Wextra -o timer timer.c -lncurses -lm
```

## Usage

```
./timer [-t up|down] [-d DURATION]
```

| Option | Description |
| --- | --- |
| `-t`, `--type up\|down` | Timer type: count up or count down |
| `-d`, `--duration TIME` | Countdown length (see formats below) |
| `-h`, `--help` | Show help |

With no arguments, an interactive menu lets you choose the timer type, then asks for a duration if you pick countdown.

### Examples

```
./timer                     # interactive menu
./timer -t up               # stopwatch
./timer -t down -d 25:00    # 25 minute countdown
./timer -d 90               # 90 second countdown (-t down is implied)
./timer -t down             # asks for the duration in the UI
./timer -d 1h30m            # 1 hour 30 minute countdown
```

### Duration formats

| Format | Meaning |
| --- | --- |
| `90` | 90 seconds |
| `5:00` | 5 minutes |
| `1:30:00` | 1 hour 30 minutes |
| `1h30m` | 1 hour 30 minutes |
| `45s` | 45 seconds |

The maximum is 99:59:59.

## Keys

| Key | Action |
| --- | --- |
| `Space` | Pause / resume |
| `r` | Reset |
| `q` | Quit |

In the menu: `Up`/`Down` (or `j`/`k`) to move, `Enter` to select, `1`/`2` as shortcuts, `q` to quit. At the duration prompt, press `Enter` on an empty line to quit.

## Notes

- Timing uses a monotonic clock (`CLOCK_MONOTONIC`), so changes to the system time don't affect the timer.
- The display refreshes about ten times per second.
