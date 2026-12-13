using System.Diagnostics;

namespace AutoHideBrowser;

internal sealed class ManagedWindowState
{
    public IntPtr Hwnd { get; init; }
    public uint Pid { get; init; }
    public bool WasMaximized { get; set; }
    public NativeMethods.RECT OriginalRect { get; set; }
    public int LastDetectedTopPx { get; set; }
    public int LastDetectedLeftPx { get; set; }
    public int LastDetectedRightPx { get; set; }
    public int LastDetectedBottomPx { get; set; }
    public float CurrentTopProgress { get; set; }
    public float CurrentLeftProgress { get; set; }
    public bool TargetTopHidden { get; set; }
    public bool TargetLeftHidden { get; set; }
    public DateTime? TopLeaveTimeUtc { get; set; }
    public DateTime? LeftLeaveTimeUtc { get; set; }
    public bool TaskbarApproachActive { get; set; }
    public DateTime? TaskbarLeaveTimeUtc { get; set; }
    public bool UserManuallyResized { get; set; }
    public NativeMethods.RECT LastAppliedRect { get; set; }
    public bool HasAppliedGeometry { get; set; }
    public int FrameLeft { get; set; }
    public int FrameTop { get; set; }
    public int FrameRight { get; set; }
    public int FrameBottom { get; set; }
    public bool HasRegionApplied { get; set; }
    public DateTime LastTickUtc { get; set; } = DateTime.UtcNow;
    public DateTime AdoptedUtc { get; set; } = DateTime.UtcNow;
    public DateTime LastSetWindowPosUtc { get; set; } = DateTime.MinValue;
    public bool DwmMarginsCaptured { get; set; }
    public uint CapturedDpi { get; set; }
    public int? PendingTopPx { get; set; }
    public int? PendingLeftPx { get; set; }
    public int? PendingRightPx { get; set; }
    public int? PendingBottomPx { get; set; }
}

internal sealed class AutoHideController : IDisposable
{
    private readonly AppSettings _settings;
    private readonly UiaInspector _uiaInspector;
    private readonly Dictionary<IntPtr, ManagedWindowState> _managedWindows = new();
    private readonly Dictionary<uint, string> _pidNameCache = new();
    private readonly System.Windows.Forms.Timer _tickTimer;

    private IntPtr _lastManagedHwnd;
    private uint _lastManagedPid;
    private DateTime _lastPidCacheClearUtc = DateTime.UtcNow;
    private bool _wasMouseDown;
    private bool _disposed;

    public AutoHideController(AppSettings settings)
    {
        _settings = settings;
        _uiaInspector = new UiaInspector();
        _tickTimer = new System.Windows.Forms.Timer
        {
            Interval = 33
        };
        _tickTimer.Tick += (_, _) => Tick();
        _tickTimer.Start();
    }

    public int? LiveDetectedTopPx =>
        _lastManagedHwnd != IntPtr.Zero && _managedWindows.TryGetValue(_lastManagedHwnd, out var st) && st.LastDetectedTopPx > 0
            ? st.LastDetectedTopPx
            : null;

    public int? LiveDetectedLeftPx =>
        _lastManagedHwnd != IntPtr.Zero && _managedWindows.TryGetValue(_lastManagedHwnd, out var st)
            ? st.LastDetectedLeftPx
            : null;

    public int? LiveDetectedRightPx =>
        _lastManagedHwnd != IntPtr.Zero && _managedWindows.TryGetValue(_lastManagedHwnd, out var st)
            ? st.LastDetectedRightPx
            : null;

    public int? LiveDetectedBottomPx =>
        _lastManagedHwnd != IntPtr.Zero && _managedWindows.TryGetValue(_lastManagedHwnd, out var st)
            ? st.LastDetectedBottomPx
            : null;

    public void OnSettingsChanged()
    {
        if (!_settings.Enabled)
        {
            RestoreAllWindows();
            return;
        }

        // Reset manual resize flag if user re-enabled or changed settings explicitly.
        foreach (ManagedWindowState state in _managedWindows.Values)
        {
            state.UserManuallyResized = false;
            NativeMethods.TrySetCornerPreference(
                state.Hwnd,
                _settings.HideRoundedCorners ? NativeMethods.DWMWCP_DONOTROUND : NativeMethods.DWMWCP_DEFAULT);
        }
    }

    public void ReattachAll()
    {
        foreach (ManagedWindowState state in _managedWindows.Values)
        {
            state.UserManuallyResized = false;
        }
    }

    public void RestoreAllWindows()
    {
        _uiaInspector.ClearTarget();
        IntPtr[] hwnds = _managedWindows.Keys.ToArray();
        foreach (IntPtr hwnd in hwnds)
        {
            if (_managedWindows.TryGetValue(hwnd, out ManagedWindowState? state))
            {
                RestoreWindow(state);
                _managedWindows.Remove(hwnd);
            }
        }

        _lastManagedHwnd = IntPtr.Zero;
        _lastManagedPid = 0;
        _tickTimer.Interval = 33;
    }

    private void Tick()
    {
        if (_disposed)
        {
            return;
        }

        PruneClosedWindows();

        if (!_settings.Enabled)
        {
            return;
        }

        if (DateTime.UtcNow - _lastPidCacheClearUtc > TimeSpan.FromSeconds(15))
        {
            _pidNameCache.Clear();
            _lastPidCacheClearUtc = DateTime.UtcNow;
        }

        bool isMouseDown = NativeMethods.IsMouseButtonDown();
        if (isMouseDown)
        {
            // Pause state transitions while dragging tabs, moving windows, or selecting text.
            _wasMouseDown = true;
            return;
        }

        IntPtr fgHwnd = NativeMethods.GetForegroundWindow();
        if (fgHwnd == IntPtr.Zero)
        {
            _wasMouseDown = false;
            return;
        }

        NativeMethods.GetWindowThreadProcessId(fgHwnd, out uint fgPid);
        bool isTargetProcess = IsTargetBrowserProcess(fgPid);
        string fgClass = NativeMethods.GetWindowClassName(fgHwnd);
        bool isTaskbarForeground = fgClass == "Shell_TrayWnd" || fgClass == "Shell_SecondaryTrayWnd";

        bool isSecondaryPopupOpen = false;
        bool isTaskbarForegroundActive = false;
        ManagedWindowState? activeState = null;

        if (isTargetProcess && IsEligibleMainBrowserWindow(fgHwnd, out bool isFullscreen))
        {
            if (isFullscreen)
            {
                // Never interfere with native F11 fullscreen windows.
                if (_managedWindows.TryGetValue(fgHwnd, out var fsState))
                {
                    ClearRegionIfNeeded(fsState);
                    _managedWindows.Remove(fgHwnd);
                }
                _uiaInspector.ClearTarget();
                _wasMouseDown = false;
                return;
            }

            if (_managedWindows.TryGetValue(fgHwnd, out activeState))
            {
                if (activeState.UserManuallyResized)
                {
                    // Re-attach automatically if user clicks Maximize again.
                    if (NativeMethods.IsZoomed(fgHwnd))
                    {
                        activeState.UserManuallyResized = false;
                        activeState.WasMaximized = true;
                        activeState.AdoptedUtc = DateTime.UtcNow;
                        activeState.LastSetWindowPosUtc = DateTime.UtcNow;
                        activeState.DwmMarginsCaptured = false;
                        InitializeEstimatedDwmMargins(activeState, NativeMethods.GetDpiForWindow(fgHwnd));
                        NativeMethods.ShowWindow(fgHwnd, NativeMethods.SW_RESTORE);
                    }
                    else
                    {
                        _wasMouseDown = false;
                        return;
                    }
                }
                else if (_wasMouseDown && activeState.HasAppliedGeometry && NativeMethods.GetWindowRect(fgHwnd, out var actualRect))
                {
                    if (!actualRect.RoughlyEquals(activeState.LastAppliedRect, 20))
                    {
                        activeState.UserManuallyResized = true;
                        ClearRegionIfNeeded(activeState);
                        _wasMouseDown = false;
                        return;
                    }
                }
            }
            else if (ShouldAdoptWindow(fgHwnd))
            {
                activeState = AdoptWindow(fgHwnd, fgPid);
            }
        }
        else if (isTargetProcess && _lastManagedHwnd != IntPtr.Zero && fgPid == _lastManagedPid &&
                 _managedWindows.TryGetValue(_lastManagedHwnd, out var prevState) &&
                 NativeMethods.IsWindow(_lastManagedHwnd) && !NativeMethods.IsIconic(_lastManagedHwnd))
        {
            // A secondary browser window/popup (extension popup, menu, omnibox popup) is foreground.
            activeState = prevState;
            isSecondaryPopupOpen = true;
        }
        else if (isTaskbarForeground && _lastManagedHwnd != IntPtr.Zero &&
                 _managedWindows.TryGetValue(_lastManagedHwnd, out var prevTbState) &&
                 NativeMethods.IsWindow(_lastManagedHwnd) && !NativeMethods.IsIconic(_lastManagedHwnd))
        {
            // Keep tracking the active managed window while the auto-hide Windows taskbar is interacted with.
            activeState = prevTbState;
            isTaskbarForegroundActive = true;
        }

        _wasMouseDown = false;

        if (activeState is null || activeState.UserManuallyResized)
        {
            _uiaInspector.ClearTarget();
            _tickTimer.Interval = 33;
            return;
        }

        _lastManagedHwnd = activeState.Hwnd;
        _lastManagedPid = activeState.Pid;

        DateTime now = DateTime.UtcNow;
        uint currentDpi = NativeMethods.GetDpiForWindow(activeState.Hwnd);

        if (!NativeMethods.IsZoomed(activeState.Hwnd) &&
            (now - activeState.LastSetWindowPosUtc).TotalMilliseconds >= 150 &&
            (!activeState.DwmMarginsCaptured || (currentDpi != 0 && currentDpi != activeState.CapturedDpi)))
        {
            TryCaptureStableDwmMargins(activeState, currentDpi);
        }

        if (!NativeMethods.TryGetMonitorInfoForWindow(activeState.Hwnd, out NativeMethods.MONITORINFO monInfo))
        {
            return;
        }

        if (!NativeMethods.GetCursorPos(out NativeMethods.POINT cursor))
        {
            return;
        }

        NativeMethods.RECT work = monInfo.rcWork;
        NativeMethods.RECT mon = monInfo.rcMonitor;

        NativeMethods.TryGetExtendedFrameBounds(activeState.Hwnd, out NativeMethods.RECT extFrame);
        _uiaInspector.SetTarget(activeState.Hwnd, activeState.Pid, extFrame);
        UiaSnapshot uia = _uiaInspector.GetSnapshot();

        bool isCurrentlyAnimating =
            Math.Abs(activeState.CurrentTopProgress - (activeState.TargetTopHidden ? 1f : 0f)) > 0.001f ||
            Math.Abs(activeState.CurrentLeftProgress - (activeState.TargetLeftHidden ? 1f : 0f)) > 0.001f;

        bool isSettledForUia =
            !isCurrentlyAnimating &&
            (now - activeState.LastSetWindowPosUtc).TotalMilliseconds >= 350 &&
            uia.TimestampUtc > activeState.LastSetWindowPosUtc.AddMilliseconds(250);

        if (uia.TargetHwnd == activeState.Hwnd && isSettledForUia)
        {
            int? pendingTop = activeState.PendingTopPx;
            activeState.LastDetectedTopPx = AcceptStableMetric(
                activeState.LastDetectedTopPx,
                uia.DetectedTopChromePx,
                ref pendingTop,
                !isSecondaryPopupOpen);
            activeState.PendingTopPx = pendingTop;

            int? pendingLeft = activeState.PendingLeftPx;
            activeState.LastDetectedLeftPx = AcceptStableMetric(
                activeState.LastDetectedLeftPx,
                uia.DetectedLeftChromePx,
                ref pendingLeft,
                !isSecondaryPopupOpen && cursor.X > work.Left + _settings.LeftExpandedKeepOpenPx);
            activeState.PendingLeftPx = pendingLeft;

            int? pendingRight = activeState.PendingRightPx;
            int? rightCandidate = uia.DetectedRightChromePx is int r && r <= 20 ? r : null;
            activeState.LastDetectedRightPx = AcceptStableMetric(
                activeState.LastDetectedRightPx,
                rightCandidate,
                ref pendingRight,
                !isSecondaryPopupOpen);
            activeState.PendingRightPx = pendingRight;

            int? pendingBottom = activeState.PendingBottomPx;
            int? bottomCandidate = uia.DetectedBottomChromePx is int b && b <= 20 ? b : null;
            activeState.LastDetectedBottomPx = AcceptStableMetric(
                activeState.LastDetectedBottomPx,
                bottomCandidate,
                ref pendingBottom,
                !activeState.TaskbarApproachActive && !isTaskbarForegroundActive);
            activeState.PendingBottomPx = pendingBottom;
        }

        int effectiveTopPx = GetEffectiveTopPx(activeState);
        int effectiveLeftPx = GetEffectiveLeftPx(activeState);
        int effectiveRightBleedPx = GetEffectiveRightBleedPx(activeState);
        int effectiveBottomBleedPx = GetEffectiveBottomBleedPx(activeState);

        bool cursorInMonitorX = cursor.X >= mon.Left && cursor.X <= mon.Right;
        bool cursorInMonitorY = cursor.Y >= mon.Top && cursor.Y <= mon.Bottom;

        // Top bar hover & keep-open state machine.
        if (_settings.AutoHideTop && effectiveTopPx > 0)
        {
            bool triggerTop = (cursorInMonitorX && cursor.Y <= work.Top + _settings.HoverTriggerPx)
                              || (uia.TargetHwnd == activeState.Hwnd && uia.IsTopChromeFocused)
                              || isSecondaryPopupOpen;

            bool keepOpenTop = (cursorInMonitorX && cursor.Y <= work.Top + effectiveTopPx + _settings.TopKeepOpenExtraPx)
                               || (uia.TargetHwnd == activeState.Hwnd && uia.IsTopChromeFocused)
                               || isSecondaryPopupOpen;

            if (triggerTop)
            {
                activeState.TargetTopHidden = false;
                activeState.TopLeaveTimeUtc = null;
            }
            else if (!activeState.TargetTopHidden && keepOpenTop)
            {
                activeState.TopLeaveTimeUtc = null;
            }
            else if (!activeState.TargetTopHidden)
            {
                activeState.TopLeaveTimeUtc ??= now;
                if ((now - activeState.TopLeaveTimeUtc.Value).TotalMilliseconds >= _settings.HideDelayMs)
                {
                    activeState.TargetTopHidden = true;
                }
            }
        }
        else
        {
            activeState.TargetTopHidden = false;
            activeState.TopLeaveTimeUtc = null;
        }

        // Left bar (vertical tabs) hover & keep-open state machine.
        if (_settings.AutoHideLeft && effectiveLeftPx > 0)
        {
            bool triggerLeft = (cursorInMonitorY && cursor.X <= work.Left + _settings.HoverTriggerPx)
                               || (uia.TargetHwnd == activeState.Hwnd && uia.IsLeftChromeFocused);

            int leftKeepZone = Math.Max(effectiveLeftPx + 24, _settings.LeftExpandedKeepOpenPx);
            bool keepOpenLeft = (cursorInMonitorY && cursor.X <= work.Left + leftKeepZone)
                                || (uia.TargetHwnd == activeState.Hwnd && uia.IsLeftChromeFocused)
                                || isSecondaryPopupOpen;

            if (triggerLeft)
            {
                activeState.TargetLeftHidden = false;
                activeState.LeftLeaveTimeUtc = null;
            }
            else if (!activeState.TargetLeftHidden && keepOpenLeft)
            {
                activeState.LeftLeaveTimeUtc = null;
            }
            else if (!activeState.TargetLeftHidden)
            {
                activeState.LeftLeaveTimeUtc ??= now;
                if ((now - activeState.LeftLeaveTimeUtc.Value).TotalMilliseconds >= _settings.HideDelayMs)
                {
                    activeState.TargetLeftHidden = true;
                }
            }
        }
        else
        {
            activeState.TargetLeftHidden = false;
            activeState.LeftLeaveTimeUtc = null;
        }

        // Dynamic bottom-edge taskbar approach logic (for auto-hidden Windows taskbar).
        bool taskbarAutoHidden = work.Bottom == mon.Bottom;
        if (taskbarAutoHidden)
        {
            if (isTaskbarForegroundActive || (cursorInMonitorX && cursor.Y >= mon.Bottom - _settings.TaskbarHoverApproachPx))
            {
                activeState.TaskbarApproachActive = true;
                activeState.TaskbarLeaveTimeUtc = null;
            }
            else if (activeState.TaskbarApproachActive)
            {
                if (cursorInMonitorX && cursor.Y >= mon.Bottom - 64)
                {
                    activeState.TaskbarLeaveTimeUtc = null;
                }
                else
                {
                    activeState.TaskbarLeaveTimeUtc ??= now;
                    if ((now - activeState.TaskbarLeaveTimeUtc.Value).TotalMilliseconds >= 220)
                    {
                        activeState.TaskbarApproachActive = false;
                    }
                }
            }
        }
        else
        {
            activeState.TaskbarApproachActive = false;
            activeState.TaskbarLeaveTimeUtc = null;
        }

        // Advance progress toward target.
        float dtMs = (float)Math.Clamp((now - activeState.LastTickUtc).TotalMilliseconds, 1.0, 100.0);
        activeState.LastTickUtc = now;

        float desiredTop = activeState.TargetTopHidden ? 1f : 0f;
        float desiredLeft = activeState.TargetLeftHidden ? 1f : 0f;

        if (_settings.SmoothAnimation)
        {
            float step = dtMs / Math.Max(40f, _settings.AnimationDurationMs);
            activeState.CurrentTopProgress = MoveToward(activeState.CurrentTopProgress, desiredTop, step);
            activeState.CurrentLeftProgress = MoveToward(activeState.CurrentLeftProgress, desiredLeft, step);
        }
        else
        {
            activeState.CurrentTopProgress = desiredTop;
            activeState.CurrentLeftProgress = desiredLeft;
        }

        bool isAnimating =
            Math.Abs(activeState.CurrentTopProgress - desiredTop) > 0.001f ||
            Math.Abs(activeState.CurrentLeftProgress - desiredLeft) > 0.001f;

        _tickTimer.Interval = isAnimating ? 16 : 33;

        ApplyWindowGeometry(activeState, monInfo, effectiveTopPx, effectiveLeftPx, effectiveRightBleedPx, effectiveBottomBleedPx);
    }

    private int GetEffectiveCornerTrimPx(ManagedWindowState state)
    {
        if (!_settings.HideRoundedCorners)
        {
            return 0;
        }

        if (_settings.RoundedCornerTrimPx > 0)
        {
            return _settings.RoundedCornerTrimPx;
        }

        uint dpi = NativeMethods.GetDpiForWindow(state.Hwnd);
        if (dpi == 0)
        {
            dpi = 96;
        }
        return (int)Math.Round(9.0 * dpi / 96.0);
    }

    private int GetEffectiveTopPx(ManagedWindowState state)
    {
        if (!_settings.AutoHideTop)
        {
            return 0;
        }

        int baseTop;
        if (!_settings.AutoDetectChromeSize && _settings.ManualTopOffsetPx > 0)
        {
            baseTop = _settings.ManualTopOffsetPx;
        }
        else if (state.LastDetectedTopPx > 0)
        {
            baseTop = state.LastDetectedTopPx;
        }
        else if (_settings.ManualTopOffsetPx > 0)
        {
            baseTop = _settings.ManualTopOffsetPx;
        }
        else
        {
            uint dpi = NativeMethods.GetDpiForWindow(state.Hwnd);
            if (dpi == 0)
            {
                dpi = 96;
            }
            baseTop = (int)Math.Round(44.0 * (dpi / 96.0));
        }

        return baseTop + GetEffectiveCornerTrimPx(state);
    }

    private int GetEffectiveLeftPx(ManagedWindowState state)
    {
        if (!_settings.AutoHideLeft)
        {
            return 0;
        }

        if (!_settings.AutoDetectChromeSize && _settings.ManualLeftOffsetPx > 0)
        {
            return _settings.ManualLeftOffsetPx;
        }

        if (state.LastDetectedLeftPx > 0)
        {
            return state.LastDetectedLeftPx;
        }

        return _settings.ManualLeftOffsetPx;
    }

    private int GetEffectiveRightBleedPx(ManagedWindowState state)
    {
        if (!_settings.HideEdgeBorders)
        {
            return 0;
        }

        if (!_settings.AutoDetectChromeSize)
        {
            return _settings.MinRightBorderBleedPx;
        }

        return Math.Max(state.LastDetectedRightPx, _settings.MinRightBorderBleedPx);
    }

    private int GetEffectiveBottomBleedPx(ManagedWindowState state)
    {
        int baseBleed;
        if (!_settings.HideEdgeBorders)
        {
            baseBleed = 0;
        }
        else if (!_settings.AutoDetectChromeSize)
        {
            baseBleed = _settings.MinBottomBorderBleedPx;
        }
        else
        {
            baseBleed = Math.Max(state.LastDetectedBottomPx, _settings.MinBottomBorderBleedPx);
        }

        return baseBleed + GetEffectiveCornerTrimPx(state);
    }

    private static float MoveToward(float current, float target, float maxDelta)
    {
        if (Math.Abs(target - current) <= maxDelta)
        {
            return target;
        }
        return current < target ? current + maxDelta : current - maxDelta;
    }

    private static float EaseOutCubic(float t)
    {
        float inv = 1f - Math.Clamp(t, 0f, 1f);
        return 1f - (inv * inv * inv);
    }

    private void ApplyWindowGeometry(
        ManagedWindowState state,
        NativeMethods.MONITORINFO monInfo,
        int effectiveTopPx,
        int effectiveLeftPx,
        int effectiveRightBleedPx,
        int effectiveBottomBleedPx)
    {
        // Ease progress: smooth deceleration when hiding and revealing.
        float topCurve = state.TargetTopHidden
            ? EaseOutCubic(state.CurrentTopProgress)
            : 1f - EaseOutCubic(1f - state.CurrentTopProgress);

        float leftCurve = state.TargetLeftHidden
            ? EaseOutCubic(state.CurrentLeftProgress)
            : 1f - EaseOutCubic(1f - state.CurrentLeftProgress);

        int hideTop = (int)Math.Round(effectiveTopPx * topCurve);
        int hideLeft = (int)Math.Round(effectiveLeftPx * leftCurve);

        NativeMethods.RECT work = monInfo.rcWork;
        NativeMethods.RECT mon = monInfo.rcMonitor;

        int visBottom;
        if (work.Bottom == mon.Bottom)
        {
            // Retract slightly above the bottom edge only when approaching/using an auto-hidden Windows taskbar.
            visBottom = state.TaskbarApproachActive
                ? mon.Bottom - Math.Max(1, _settings.BottomTaskbarMarginPx)
                : mon.Bottom + effectiveBottomBleedPx;
        }
        else
        {
            // Docked taskbar: tuck Edge's thin bottom border neatly behind the taskbar.
            visBottom = work.Bottom + effectiveBottomBleedPx;
        }

        int visLeft = work.Left - hideLeft;
        int visTop = work.Top - hideTop;
        int visRight = work.Right + effectiveRightBleedPx;

        int winX = visLeft - state.FrameLeft;
        int winY = visTop - state.FrameTop;
        int winW = (visRight - visLeft) + state.FrameLeft + state.FrameRight;
        int winH = (visBottom - visTop) + state.FrameTop + state.FrameBottom;

        var targetRect = new NativeMethods.RECT
        {
            Left = winX,
            Top = winY,
            Right = winX + winW,
            Bottom = winY + winH
        };

        if (!state.HasAppliedGeometry || !targetRect.RoughlyEquals(state.LastAppliedRect, 0))
        {
            NativeMethods.SetWindowPos(
                state.Hwnd,
                IntPtr.Zero,
                winX,
                winY,
                winW,
                winH,
                NativeMethods.SWP_NOZORDER | NativeMethods.SWP_NOACTIVATE | NativeMethods.SWP_NOSENDCHANGING);

            state.LastSetWindowPosUtc = DateTime.UtcNow;
            state.LastAppliedRect = targetRect;
            state.HasAppliedGeometry = true;
        }

        // On multi-monitor setups, clip overhanging off-screen pixels so the shifted browser doesn't bleed into adjacent monitors.
        if (Screen.AllScreens.Length > 1 && (hideTop > 0 || hideLeft > 0 || effectiveRightBleedPx > 0 || effectiveBottomBleedPx > 0))
        {
            int rgnLeft = work.Left - winX;
            int rgnTop = work.Top - winY;
            int rgnRight = work.Right - winX;
            int rgnBottom = Math.Min(visBottom, work.Bottom) - winY;

            IntPtr hRgn = NativeMethods.CreateRectRgn(rgnLeft, rgnTop, rgnRight, rgnBottom);
            if (hRgn != IntPtr.Zero)
            {
                if (NativeMethods.SetWindowRgn(state.Hwnd, hRgn, true) == 0)
                {
                    NativeMethods.DeleteObject(hRgn);
                }
                else
                {
                    state.HasRegionApplied = true;
                }
            }
        }
        else
        {
            ClearRegionIfNeeded(state);
        NativeMethods.TrySetCornerPreference(state.Hwnd, NativeMethods.DWMWCP_DEFAULT);
        }
    }

    private ManagedWindowState AdoptWindow(IntPtr hwnd, uint pid)
    {
        NativeMethods.GetWindowRect(hwnd, out NativeMethods.RECT originalRect);
        bool wasMaximized = NativeMethods.IsZoomed(hwnd);

        if (wasMaximized)
        {
            NativeMethods.ShowWindow(hwnd, NativeMethods.SW_RESTORE);
        }

        DateTime now = DateTime.UtcNow;
        uint dpi = NativeMethods.GetDpiForWindow(hwnd);
        var state = new ManagedWindowState
        {
            Hwnd = hwnd,
            Pid = pid,
            WasMaximized = wasMaximized,
            OriginalRect = originalRect,
            AdoptedUtc = now,
            LastSetWindowPosUtc = now,
            DwmMarginsCaptured = false
        };

        InitializeEstimatedDwmMargins(state, dpi);
        if (!wasMaximized)
        {
            TryCaptureStableDwmMargins(state, dpi);
        }

        if (_settings.HideRoundedCorners)
        {
            NativeMethods.TrySetCornerPreference(hwnd, NativeMethods.DWMWCP_DONOTROUND);
        }

        _managedWindows[hwnd] = state;
        return state;
    }

    private static void InitializeEstimatedDwmMargins(ManagedWindowState state, uint dpi)
    {
        uint effectiveDpi = dpi == 0 ? 96u : dpi;
        int estBorder = (int)Math.Round(7.0 * effectiveDpi / 96.0);
        state.FrameLeft = estBorder;
        state.FrameTop = 0;
        state.FrameRight = estBorder;
        state.FrameBottom = estBorder;
        state.CapturedDpi = effectiveDpi;
    }

    private static void TryCaptureStableDwmMargins(ManagedWindowState state, uint dpi)
    {
        if (!NativeMethods.GetWindowRect(state.Hwnd, out NativeMethods.RECT winRect) ||
            !NativeMethods.TryGetExtendedFrameBounds(state.Hwnd, out NativeMethods.RECT extRect))
        {
            return;
        }

        int fl = extRect.Left - winRect.Left;
        int ft = extRect.Top - winRect.Top;
        int fr = winRect.Right - extRect.Right;
        int fb = winRect.Bottom - extRect.Bottom;

        if (fl < 0 || fl > 24 || ft < 0 || ft > 24 || fr < 0 || fr > 24 || fb < 0 || fb > 24)
        {
            return;
        }

        // Restored Windows 11 frames have symmetric left/right resize borders; asymmetry indicates DWM is still mid-transition.
        if (Math.Abs(fl - fr) > 2)
        {
            return;
        }

        if (state.WasMaximized && fl == 0 && fr == 0 && fb == 0 &&
            (DateTime.UtcNow - state.AdoptedUtc).TotalMilliseconds < 400)
        {
            return;
        }

        state.FrameLeft = fl;
        state.FrameTop = ft;
        state.FrameRight = fr;
        state.FrameBottom = fb;
        state.DwmMarginsCaptured = true;
        if (dpi != 0)
        {
            state.CapturedDpi = dpi;
        }
    }

    private static int AcceptStableMetric(int currentVal, int? newVal, ref int? pendingVal, bool allowUpdate)
    {
        if (!allowUpdate || !newVal.HasValue)
        {
            pendingVal = null;
            return currentVal;
        }

        if (newVal.Value == currentVal || (currentVal > 0 && Math.Abs(newVal.Value - currentVal) <= 1))
        {
            pendingVal = null;
            return currentVal;
        }

        if (pendingVal.HasValue && Math.Abs(pendingVal.Value - newVal.Value) <= 1)
        {
            pendingVal = null;
            return newVal.Value;
        }

        pendingVal = newVal.Value;
        return currentVal;
    }

    private bool ShouldAdoptWindow(IntPtr hwnd)
    {
        if (NativeMethods.IsZoomed(hwnd))
        {
            return true;
        }

        if (!NativeMethods.TryGetMonitorInfoForWindow(hwnd, out var monInfo) ||
            !NativeMethods.GetWindowRect(hwnd, out var winRect))
        {
            return false;
        }

        long workArea = Math.Max(1L, (long)monInfo.rcWork.Width * monInfo.rcWork.Height);
        long winArea = Math.Max(0L, (long)winRect.Width * winRect.Height);
        return (double)winArea / workArea >= 0.85;
    }

    private static bool IsEligibleMainBrowserWindow(IntPtr hwnd, out bool isFullscreen)
    {
        isFullscreen = false;

        if (!NativeMethods.IsWindow(hwnd) || !NativeMethods.IsWindowVisible(hwnd) || NativeMethods.IsIconic(hwnd))
        {
            return false;
        }

        string className = NativeMethods.GetWindowClassName(hwnd);
        if (!string.Equals(className, "Chrome_WidgetWin_1", StringComparison.Ordinal))
        {
            return false;
        }

        long style = NativeMethods.GetWindowStyle(hwnd);
        bool hasChromeStyle = (style & (NativeMethods.WS_CAPTION | NativeMethods.WS_THICKFRAME)) != 0;

        if (NativeMethods.GetWindowRect(hwnd, out var winRect) &&
            NativeMethods.TryGetMonitorInfoForWindow(hwnd, out var monInfo))
        {
            bool coversMonitor = winRect.RoughlyEquals(monInfo.rcMonitor, 4);
            if (coversMonitor && (style & NativeMethods.WS_CAPTION) == 0)
            {
                isFullscreen = true;
                return true;
            }
        }

        return hasChromeStyle && (style & NativeMethods.WS_POPUP) == 0;
    }

    private bool IsTargetBrowserProcess(uint pid)
    {
        if (pid == 0)
        {
            return false;
        }

        if (!_pidNameCache.TryGetValue(pid, out string? processName))
        {
            try
            {
                using Process proc = Process.GetProcessById((int)pid);
                processName = proc.ProcessName;
            }
            catch
            {
                processName = string.Empty;
            }
            _pidNameCache[pid] = processName;
        }

        if (string.IsNullOrEmpty(processName))
        {
            return false;
        }

        foreach (string target in _settings.TargetProcesses)
        {
            if (string.Equals(processName, target, StringComparison.OrdinalIgnoreCase))
            {
                return true;
            }
        }

        return false;
    }

    private static void ClearRegionIfNeeded(ManagedWindowState state)
    {
        if (state.HasRegionApplied && NativeMethods.IsWindow(state.Hwnd))
        {
            NativeMethods.SetWindowRgn(state.Hwnd, IntPtr.Zero, true);
            state.HasRegionApplied = false;
        }
    }

    private static void RestoreWindow(ManagedWindowState state)
    {
        if (!NativeMethods.IsWindow(state.Hwnd))
        {
            return;
        }

        ClearRegionIfNeeded(state);
        NativeMethods.TrySetCornerPreference(state.Hwnd, NativeMethods.DWMWCP_DEFAULT);

        if (state.WasMaximized)
        {
            if (NativeMethods.TryGetMonitorInfoForWindow(state.Hwnd, out var monInfo))
            {
                NativeMethods.RECT work = monInfo.rcWork;
                NativeMethods.SetWindowPos(
                    state.Hwnd,
                    IntPtr.Zero,
                    work.Left - state.FrameLeft,
                    work.Top - state.FrameTop,
                    work.Width + state.FrameLeft + state.FrameRight,
                    work.Height + state.FrameTop + state.FrameBottom,
                    NativeMethods.SWP_NOZORDER | NativeMethods.SWP_NOACTIVATE);
            }
            NativeMethods.ShowWindow(state.Hwnd, NativeMethods.SW_MAXIMIZE);
        }
        else if (state.OriginalRect.Width > 100 && state.OriginalRect.Height > 100)
        {
            NativeMethods.SetWindowPos(
                state.Hwnd,
                IntPtr.Zero,
                state.OriginalRect.Left,
                state.OriginalRect.Top,
                state.OriginalRect.Width,
                state.OriginalRect.Height,
                NativeMethods.SWP_NOZORDER | NativeMethods.SWP_NOACTIVATE);
        }
    }

    private void PruneClosedWindows()
    {
        if (_managedWindows.Count == 0)
        {
            return;
        }

        List<IntPtr>? toRemove = null;
        foreach (IntPtr hwnd in _managedWindows.Keys)
        {
            if (!NativeMethods.IsWindow(hwnd))
            {
                toRemove ??= new List<IntPtr>();
                toRemove.Add(hwnd);
            }
        }

        if (toRemove is not null)
        {
            foreach (IntPtr hwnd in toRemove)
            {
                _managedWindows.Remove(hwnd);
                if (_lastManagedHwnd == hwnd)
                {
                    _lastManagedHwnd = IntPtr.Zero;
                    _lastManagedPid = 0;
                }
            }
        }
    }

    public void Dispose()
    {
        if (_disposed)
        {
            return;
        }

        _disposed = true;
        _tickTimer.Stop();
        _tickTimer.Dispose();
        RestoreAllWindows();
        _uiaInspector.Dispose();
    }
}
