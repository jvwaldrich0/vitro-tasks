<div align="center">

<img src="data/icon.svg" alt="" width="96">

# Vitro Tasks

**A to-do list of dark and light glass, for KDE Plasma 6. On its own, or in step with Todoist.**

![KDE Plasma 6](https://img.shields.io/badge/KDE_Plasma-6-1D99F3?logo=kde&logoColor=white)
![Qt 6](https://img.shields.io/badge/Qt-6-41CD52?logo=qt&logoColor=white)
[![GPL-3.0-or-later](https://img.shields.io/badge/license-GPL--3.0--or--later-green)](LICENSE)

<a href="docs/demo.mp4"><img src="docs/demo.webp" alt="27-second tour: a task is typed with its day, hour and list, another one is dragged to Friday, a subtask is checked, a task is completed and brought back, the window gets narrow, and the dark and light glass" width="100%"></a>

<img src="docs/dark.webp" alt="My day in dark glass, with the details of a task beside the list" width="860">
<img src="docs/light.webp" alt="My day in light glass" width="860">

</div>

Made to sit next to [Vitro](https://github.com/jvwaldrich0/vitro), [Vitro Calculator](https://github.com/jvwaldrich0/vitro-calculator) and [Vitro Disks](https://github.com/jvwaldrich0/vitro-disks). It works with any Plasma theme, and follows your colors and accent. The layout follows the one of [Any.do](https://www.any.do).

- **Type it as you say it**: `Dentist tomorrow at 2pm #home p1 @health` gets its day, hour, list, priority and label. English, Portuguese and Spanish.
- **My day, the next 7 days, everything**: drag a task to another day, or to a list.
- **Repeats**: every day, every Monday and Thursday, every 3 days, the 5th of each month.
- **Notes, subtasks, priorities, labels and lists**, with search.
- **Undo** for what you complete, move or delete.
- **Reminders** at the hour of the task, with *Complete* and *In 1 hour* in the notification.
- **Any width**: in a narrow window, the lists and the open one take turns.

Without an account, everything stays in `~/.local/share/vitro-tasks/tasks.json`.

## Todoist

Optional. Choose *Connect Todoist* and paste your API token, which Todoist shows in Settings → Integrations → Developer. The token is kept in the wallet of the system. Changes made without a connection are sent when it is back.

Not here: comments, attachments, filters, sections and the people of shared projects. They stay as they are in Todoist.

Vitro Tasks is not made by, affiliated with or supported by Doist or Any.do.

## Install

You need Qt 6.9 or later, KWindowSystem 6, QtKeychain, CMake and a C++20 compiler. On Arch Linux:

```sh
sudo pacman -S --needed base-devel git cmake qt6-declarative qt6-svg qt6-tools kwindowsystem qtkeychain-qt6
git clone https://github.com/jvwaldrich0/vitro-tasks
cd vitro-tasks
./install.sh
```

It installs for your user only, in `~/.local`. `./install.sh --remove` takes it out and leaves your tasks.

## Keyboard

| Keys | |
|---|---|
| `Ctrl+N` | Add a task |
| `Ctrl+1`, `Ctrl+2`, `Ctrl+3` | My day, next 7 days, all my tasks |
| `Ctrl+F` | Search |
| `Enter`, `Space`, `Delete` | Open, complete or delete the selected task |
| `Ctrl+R` | Synchronize now |
| `Ctrl+,` | Preferences |
| `Alt+Left` | Back to the lists, in a narrow window |
| `Ctrl+W`, `Ctrl+Q` | Close the window, quit |

## Status

Early, and developed on one machine: Arch Linux, Plasma 6.7, Qt 6.12, X11. **Synchronization was only tested with a [simulated Todoist](tests/todoist.py), not with the real one yet**, so try it first with an account you can afford to get wrong. Wayland hasn't been verified yet. The interface is in English, Portuguese and Spanish; the languages are in `i18n/`.

## License

[GPL-3.0-or-later](LICENSE). See [AUTHORS](AUTHORS) for the projects it relies on.
