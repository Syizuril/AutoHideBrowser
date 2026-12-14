## Summary
Describe what this PR changes and why.

## Checklist
- [ ] Compiled `src/native` with `src\native\build.bat` (`0` warnings, `0` errors)
- [ ] Verified `objdump -p app\AutoHideBrowser.exe` imports only built-in Windows system DLLs
- [ ] Tested on Windows with Microsoft Edge (hover reveal/hide, `Ctrl+L` focus retention, vertical tabs, taskbar approach, and `Exit`/restore)
- [ ] Updated documentation (`README.md` / `README.id.md` / `CHANGELOG.md`) if user-facing behavior or settings changed
