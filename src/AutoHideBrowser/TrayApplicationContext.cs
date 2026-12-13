using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
using Microsoft.Win32;

namespace AutoHideBrowser;

internal sealed class TrayApplicationContext : ApplicationContext
{
    private const string RunRegistryPath = @"Software\Microsoft\Windows\CurrentVersion\Run";
    private const string RunValueName = "AutoHideBrowser";
    private const int HotkeyId = 0x4148; // 'AH'
    private const uint VkH = 0x48;

    private readonly AppSettings _settings;
    private readonly AutoHideController _controller;
    private readonly NotifyIcon _notifyIcon;
    private readonly HotkeyWindow _hotkeyWindow;
    private readonly Icon _activeIcon;
    private readonly Icon _pausedIcon;

    private readonly ToolStripMenuItem _miEnabled;
    private readonly ToolStripMenuItem _miAutoHideTop;
    private readonly ToolStripMenuItem _miAutoHideLeft;
    private readonly ToolStripMenuItem _miHideEdgeBorders;
    private readonly ToolStripMenuItem _miHideRoundedCorners;
    private readonly ToolStripMenuItem _miSmoothAnim;
    private readonly ToolStripMenuItem _miStartup;

    private SettingsForm? _openSettingsForm;

    public TrayApplicationContext()
    {
        _settings = AppSettings.Load();
        _controller = new AutoHideController(_settings);

        _activeIcon = CreateTrayIcon(active: true);
        _pausedIcon = CreateTrayIcon(active: false);

        _miEnabled = new ToolStripMenuItem("Active (Ctrl+Alt+H)", null, (_, _) => ToggleEnabled());
        _miAutoHideTop = new ToolStripMenuItem("Auto-Hide Top Bar (Address + Min/Max/Close)", null, (_, _) => ToggleAutoHideTop());
        _miAutoHideLeft = new ToolStripMenuItem("Auto-Hide Left Bar (Vertical Tabs)", null, (_, _) => ToggleAutoHideLeft());
        _miHideEdgeBorders = new ToolStripMenuItem("Hide Right && Bottom Edge Borders", null, (_, _) => ToggleHideEdgeBorders());
        _miHideRoundedCorners = new ToolStripMenuItem("Hide Rounded Corners", null, (_, _) => ToggleHideRoundedCorners());
        _miSmoothAnim = new ToolStripMenuItem("Smooth Slide Animation", null, (_, _) => ToggleSmoothAnimation());
        _miStartup = new ToolStripMenuItem("Start with Windows", null, (_, _) => ToggleStartup());

        var menu = new ContextMenuStrip();
        menu.Items.Add(_miEnabled);
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add(_miAutoHideTop);
        menu.Items.Add(_miAutoHideLeft);
        menu.Items.Add(_miHideEdgeBorders);
        menu.Items.Add(_miHideRoundedCorners);
        menu.Items.Add(_miSmoothAnim);
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add("Settings...", null, (_, _) => OpenSettings());
        menu.Items.Add("Restore Browser Windows", null, (_, _) =>
        {
            _controller.RestoreAllWindows();
            _controller.ReattachAll();
        });
        menu.Items.Add("Open Windows Scrollbar Settings", null, (_, _) => OpenWindowsScrollbarSettings());
        menu.Items.Add(_miStartup);
        menu.Items.Add(new ToolStripSeparator());
        menu.Items.Add("Exit", null, (_, _) => ExitApp());

        _notifyIcon = new NotifyIcon
        {
            ContextMenuStrip = menu,
            Visible = true
        };
        _notifyIcon.DoubleClick += (_, _) => ToggleEnabled();

        _hotkeyWindow = new HotkeyWindow(HotkeyId, NativeMethods.MOD_CONTROL | NativeMethods.MOD_ALT, VkH, ToggleEnabled);

        SyncMenuState();
    }

    private void ToggleEnabled()
    {
        _settings.Enabled = !_settings.Enabled;
        _settings.Save();
        _controller.OnSettingsChanged();
        SyncMenuState();
    }

    private void ToggleAutoHideTop()
    {
        _settings.AutoHideTop = !_settings.AutoHideTop;
        _settings.Save();
        _controller.OnSettingsChanged();
        SyncMenuState();
    }

    private void ToggleAutoHideLeft()
    {
        _settings.AutoHideLeft = !_settings.AutoHideLeft;
        _settings.Save();
        _controller.OnSettingsChanged();
        SyncMenuState();
    }

    private void ToggleHideEdgeBorders()
    {
        _settings.HideEdgeBorders = !_settings.HideEdgeBorders;
        _settings.Save();
        _controller.OnSettingsChanged();
        SyncMenuState();
    }

    private void ToggleHideRoundedCorners()
    {
        _settings.HideRoundedCorners = !_settings.HideRoundedCorners;
        _settings.Save();
        _controller.OnSettingsChanged();
        SyncMenuState();
    }

    private void ToggleSmoothAnimation()
    {
        _settings.SmoothAnimation = !_settings.SmoothAnimation;
        _settings.Save();
        _controller.OnSettingsChanged();
        SyncMenuState();
    }

    private void ToggleStartup()
    {
        try
        {
            using RegistryKey? key = Registry.CurrentUser.OpenSubKey(RunRegistryPath, writable: true);
            if (key is null)
            {
                return;
            }

            if (IsStartupEnabled())
            {
                key.DeleteValue(RunValueName, throwOnMissingValue: false);
            }
            else
            {
                string? exePath = Environment.ProcessPath;
                if (!string.IsNullOrEmpty(exePath))
                {
                    key.SetValue(RunValueName, $"\"{exePath}\"");
                }
            }
        }
        catch
        {
            // Ignore registry permission errors gracefully.
        }

        SyncMenuState();
    }

    private static bool IsStartupEnabled()
    {
        try
        {
            using RegistryKey? key = Registry.CurrentUser.OpenSubKey(RunRegistryPath, writable: false);
            return key?.GetValue(RunValueName) is not null;
        }
        catch
        {
            return false;
        }
    }

    private void OpenSettings()
    {
        if (_openSettingsForm is not null && !_openSettingsForm.IsDisposed)
        {
            _openSettingsForm.Activate();
            return;
        }

        _openSettingsForm = new SettingsForm(
            _settings,
            _controller.LiveDetectedTopPx,
            _controller.LiveDetectedLeftPx,
            _controller.LiveDetectedRightPx,
            _controller.LiveDetectedBottomPx);
        if (_openSettingsForm.ShowDialog() == DialogResult.OK)
        {
            CopySettings(_openSettingsForm.UpdatedSettings, _settings);
            _settings.Save();
            _controller.OnSettingsChanged();
            SyncMenuState();
        }
        _openSettingsForm.Dispose();
        _openSettingsForm = null;
    }

    private static void CopySettings(AppSettings source, AppSettings target)
    {
        target.Enabled = source.Enabled;
        target.AutoHideTop = source.AutoHideTop;
        target.AutoHideLeft = source.AutoHideLeft;
        target.HideEdgeBorders = source.HideEdgeBorders;
        target.HideRoundedCorners = source.HideRoundedCorners;
        target.RoundedCornerTrimPx = source.RoundedCornerTrimPx;
        target.SmoothAnimation = source.SmoothAnimation;
        target.AnimationDurationMs = source.AnimationDurationMs;
        target.AutoDetectChromeSize = source.AutoDetectChromeSize;
        target.ManualTopOffsetPx = source.ManualTopOffsetPx;
        target.ManualLeftOffsetPx = source.ManualLeftOffsetPx;
        target.MinRightBorderBleedPx = source.MinRightBorderBleedPx;
        target.MinBottomBorderBleedPx = source.MinBottomBorderBleedPx;
        target.TaskbarHoverApproachPx = source.TaskbarHoverApproachPx;
        target.HoverTriggerPx = source.HoverTriggerPx;
        target.HideDelayMs = source.HideDelayMs;
        target.TopKeepOpenExtraPx = source.TopKeepOpenExtraPx;
        target.LeftExpandedKeepOpenPx = source.LeftExpandedKeepOpenPx;
        target.BottomTaskbarMarginPx = source.BottomTaskbarMarginPx;
        target.TargetProcesses = source.TargetProcesses.ToArray();
    }

    private static void OpenWindowsScrollbarSettings()
    {
        try
        {
            Process.Start(new ProcessStartInfo
            {
                FileName = "ms-settings:easeofaccess-visualeffects",
                UseShellExecute = true
            });
        }
        catch
        {
            // Ignore if URI cannot be opened.
        }
    }

    private void SyncMenuState()
    {
        _miEnabled.Checked = _settings.Enabled;
        _miAutoHideTop.Checked = _settings.AutoHideTop;
        _miAutoHideLeft.Checked = _settings.AutoHideLeft;
        _miHideEdgeBorders.Checked = _settings.HideEdgeBorders;
        _miHideRoundedCorners.Checked = _settings.HideRoundedCorners;
        _miSmoothAnim.Checked = _settings.SmoothAnimation;
        _miStartup.Checked = IsStartupEnabled();

        _notifyIcon.Icon = _settings.Enabled ? _activeIcon : _pausedIcon;
        _notifyIcon.Text = _settings.Enabled
            ? "AutoHideBrowser: Active (Ctrl+Alt+H)"
            : "AutoHideBrowser: Paused (Ctrl+Alt+H)";
    }

    private void ExitApp()
    {
        _notifyIcon.Visible = false;
        _hotkeyWindow.Dispose();
        _controller.Dispose();
        _notifyIcon.Dispose();
        _activeIcon.Dispose();
        _pausedIcon.Dispose();
        ExitThread();
    }

    protected override void Dispose(bool disposing)
    {
        if (disposing)
        {
            _hotkeyWindow.Dispose();
            _controller.Dispose();
            _notifyIcon.Dispose();
            _activeIcon.Dispose();
            _pausedIcon.Dispose();
        }
        base.Dispose(disposing);
    }

    private static Icon CreateTrayIcon(bool active)
    {
        using var bmp = new Bitmap(32, 32);
        using (Graphics g = Graphics.FromImage(bmp))
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.Clear(Color.Transparent);

            Color accent = active ? Color.FromArgb(0, 120, 212) : Color.FromArgb(115, 115, 115);
            Color inner = active ? Color.FromArgb(225, 242, 255) : Color.FromArgb(220, 220, 220);

            using var bgBrush = new SolidBrush(accent);
            using var screenBrush = new SolidBrush(inner);
            using var barBrush = new SolidBrush(active ? Color.FromArgb(0, 90, 158) : Color.FromArgb(90, 90, 90));

            // Outer rounded monitor frame.
            g.FillRoundedRectangle(bgBrush, new Rectangle(2, 4, 28, 22), 4);
            // Screen area.
            g.FillRoundedRectangle(screenBrush, new Rectangle(5, 8, 22, 15), 2);
            // Top auto-hide bar indicator.
            g.FillRectangle(barBrush, 5, 7, 22, 3);
            // Left vertical tabs indicator.
            g.FillRectangle(barBrush, 5, 10, 4, 13);
            // Monitor stand.
            g.FillRectangle(bgBrush, 12, 26, 8, 3);
            g.FillRectangle(bgBrush, 9, 28, 14, 2);
        }

        IntPtr hIcon = bmp.GetHicon();
        return Icon.FromHandle(hIcon);
    }

    private sealed class HotkeyWindow : NativeWindow, IDisposable
    {
        private readonly int _id;
        private readonly Action _callback;

        public HotkeyWindow(int id, uint modifiers, uint vk, Action callback)
        {
            _id = id;
            _callback = callback;
            CreateHandle(new CreateParams());
            NativeMethods.RegisterHotKey(Handle, _id, modifiers, vk);
        }

        protected override void WndProc(ref Message m)
        {
            if (m.Msg == NativeMethods.WM_HOTKEY && m.WParam.ToInt32() == _id)
            {
                _callback();
                return;
            }
            base.WndProc(ref m);
        }

        public void Dispose()
        {
            if (Handle != IntPtr.Zero)
            {
                NativeMethods.UnregisterHotKey(Handle, _id);
                DestroyHandle();
            }
        }
    }
}

internal static class GraphicsExtensions
{
    public static void FillRoundedRectangle(this Graphics g, Brush brush, Rectangle bounds, int radius)
    {
        using var path = new GraphicsPath();
        int d = radius * 2;
        path.AddArc(bounds.X, bounds.Y, d, d, 180, 90);
        path.AddArc(bounds.Right - d, bounds.Y, d, d, 270, 90);
        path.AddArc(bounds.Right - d, bounds.Bottom - d, d, d, 0, 90);
        path.AddArc(bounds.X, bounds.Bottom - d, d, d, 90, 90);
        path.CloseFigure();
        g.FillPath(brush, path);
    }
}
