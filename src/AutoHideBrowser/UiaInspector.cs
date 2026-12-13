using System.Windows;
using System.Windows.Automation;

namespace AutoHideBrowser;

internal sealed record UiaSnapshot(
    IntPtr TargetHwnd,
    int? DetectedTopChromePx,
    int? DetectedLeftChromePx,
    int? DetectedRightChromePx,
    int? DetectedBottomChromePx,
    bool IsChromeFocused,
    bool IsTopChromeFocused,
    bool IsLeftChromeFocused,
    DateTime TimestampUtc);

internal sealed class UiaInspector : IDisposable
{
    private readonly object _lock = new();
    private readonly ManualResetEventSlim _wakeSignal = new(false);
    private readonly Thread _workerThread;

    private volatile bool _disposed;
    private IntPtr _targetHwnd;
    private uint _targetPid;
    private NativeMethods.RECT _targetExtendedFrame;
    private UiaSnapshot _latestSnapshot = new(IntPtr.Zero, null, null, null, null, false, false, false, DateTime.MinValue);

    public UiaInspector()
    {
        _workerThread = new Thread(WorkerLoop)
        {
            IsBackground = true,
            Name = "UiaInspectorThread"
        };
        _workerThread.SetApartmentState(ApartmentState.STA);
        _workerThread.Start();
    }

    public void SetTarget(IntPtr hwnd, uint pid, NativeMethods.RECT extendedFrame)
    {
        lock (_lock)
        {
            bool changed = _targetHwnd != hwnd || _targetPid != pid;
            _targetHwnd = hwnd;
            _targetPid = pid;
            _targetExtendedFrame = extendedFrame;
            if (changed)
            {
                _latestSnapshot = new(hwnd, null, null, null, null, false, false, false, DateTime.MinValue);
                _wakeSignal.Set();
            }
        }
    }

    public void ClearTarget()
    {
        lock (_lock)
        {
            _targetHwnd = IntPtr.Zero;
            _targetPid = 0;
            _latestSnapshot = new(IntPtr.Zero, null, null, null, null, false, false, false, DateTime.MinValue);
        }
    }

    public UiaSnapshot GetSnapshot()
    {
        lock (_lock)
        {
            return _latestSnapshot;
        }
    }

    private void WorkerLoop()
    {
        while (!_disposed)
        {
            IntPtr hwnd;
            uint pid;
            NativeMethods.RECT frame;

            lock (_lock)
            {
                hwnd = _targetHwnd;
                pid = _targetPid;
                frame = _targetExtendedFrame;
            }

            if (hwnd != IntPtr.Zero && pid != 0 && NativeMethods.IsWindow(hwnd))
            {
                UiaSnapshot snapshot = InspectWindow(hwnd, pid, frame);
                lock (_lock)
                {
                    if (_targetHwnd == hwnd)
                    {
                        _latestSnapshot = snapshot;
                    }
                }
                _wakeSignal.Wait(140);
                _wakeSignal.Reset();
            }
            else
            {
                _wakeSignal.Wait(300);
                _wakeSignal.Reset();
            }
        }
    }

    private static UiaSnapshot InspectWindow(IntPtr hwnd, uint pid, NativeMethods.RECT frame)
    {
        DateTime startUtc = DateTime.UtcNow;
        int? detectedTop = null;
        int? detectedLeft = null;
        int? detectedRight = null;
        int? detectedBottom = null;
        bool isChromeFocused = false;
        bool isTopFocused = false;
        bool isLeftFocused = false;

        try
        {
            NativeMethods.RECT frameBefore = frame;
            if (NativeMethods.TryGetExtendedFrameBounds(hwnd, out NativeMethods.RECT liveBefore) ||
                NativeMethods.GetWindowRect(hwnd, out liveBefore))
            {
                frameBefore = liveBefore;
            }

            AutomationElement? root = AutomationElement.FromHandle(hwnd);
            if (root is not null)
            {
                // Locate the main web viewport (ControlType.Document) to measure browser chrome.
                var docCondition = new PropertyCondition(AutomationElement.ControlTypeProperty, ControlType.Document);
                AutomationElementCollection docs = root.FindAll(TreeScope.Descendants, docCondition);

                double frameWidth = Math.Max(1, frameBefore.Width);
                double frameHeight = Math.Max(1, frameBefore.Height);
                double bestArea = 0;
                Rect bestRect = Rect.Empty;

                foreach (AutomationElement doc in docs)
                {
                    try
                    {
                        Rect rect = doc.Current.BoundingRectangle;
                        if (rect.IsEmpty || double.IsInfinity(rect.Width) || double.IsInfinity(rect.Height))
                        {
                            continue;
                        }

                        if (rect.Width >= frameWidth * 0.45 && rect.Height >= frameHeight * 0.45)
                        {
                            double area = rect.Width * rect.Height;
                            if (area > bestArea)
                            {
                                bestArea = area;
                                bestRect = rect;
                            }
                        }
                    }
                    catch
                    {
                        // Ignore transient element errors while tabs load/switch.
                    }
                }

                NativeMethods.RECT frameAfter = frameBefore;
                if (NativeMethods.TryGetExtendedFrameBounds(hwnd, out NativeMethods.RECT liveAfter) ||
                    NativeMethods.GetWindowRect(hwnd, out liveAfter))
                {
                    frameAfter = liveAfter;
                }

                if (!bestRect.IsEmpty && frameBefore.RoughlyEquals(frameAfter, 0))
                {
                    int topChrome = (int)Math.Round(bestRect.Top - frameBefore.Top);
                    if (topChrome >= 28 && topChrome <= 220)
                    {
                        detectedTop = topChrome;
                    }

                    int leftChrome = (int)Math.Round(bestRect.Left - frameBefore.Left);
                    if (leftChrome >= 0 && leftChrome < 14)
                    {
                        detectedLeft = 0;
                    }
                    else if (leftChrome >= 14 && leftChrome <= 110)
                    {
                        // Ignore >110px because Edge's vertical tabs pane is currently hover-expanded.
                        detectedLeft = leftChrome;
                    }

                    int rightChrome = (int)Math.Round(frameBefore.Right - bestRect.Right);
                    if (rightChrome >= 0 && rightChrome <= 24)
                    {
                        detectedRight = rightChrome;
                    }

                    int bottomChrome = (int)Math.Round(frameBefore.Bottom - bestRect.Bottom);
                    if (bottomChrome >= 0 && bottomChrome <= 24)
                    {
                        detectedBottom = bottomChrome;
                    }
                }

                // Check whether keyboard focus is currently in browser chrome (omnibox, menu, vertical tab item) vs web content.
                AutomationElement? focused = AutomationElement.FocusedElement;
                if (focused is not null && (uint)focused.Current.ProcessId == pid)
                {
                    ControlType ct = focused.Current.ControlType;
                    if (IsChromeControlType(ct) && !IsInsideDocument(focused))
                    {
                        isChromeFocused = true;
                        Rect fRect = focused.Current.BoundingRectangle;

                        if (ct == ControlType.TabItem && !fRect.IsEmpty && fRect.Left < frameBefore.Left + 320)
                        {
                            isLeftFocused = true;
                        }
                        else
                        {
                            isTopFocused = true;
                        }
                    }
                }
            }
        }
        catch
        {
            // UIA can throw COMException / ElementNotAvailableException during rapid tab switches.
        }

        return new UiaSnapshot(
            hwnd,
            detectedTop,
            detectedLeft,
            detectedRight,
            detectedBottom,
            isChromeFocused,
            isTopFocused,
            isLeftFocused,
            startUtc);
    }

    private static bool IsChromeControlType(ControlType ct) =>
        ct == ControlType.Edit ||
        ct == ControlType.ComboBox ||
        ct == ControlType.MenuItem ||
        ct == ControlType.Menu ||
        ct == ControlType.TabItem ||
        ct == ControlType.Button ||
        ct == ControlType.ToolBar;

    private static bool IsInsideDocument(AutomationElement element)
    {
        try
        {
            TreeWalker walker = TreeWalker.ControlViewWalker;
            AutomationElement? current = element;
            for (int depth = 0; depth < 14 && current is not null; depth++)
            {
                current = walker.GetParent(current);
                if (current is null)
                {
                    break;
                }

                if (current.Current.ControlType == ControlType.Document)
                {
                    return true;
                }
            }
        }
        catch
        {
            // Assume not inside document if tree walk fails mid-navigation.
        }

        return false;
    }

    public void Dispose()
    {
        if (_disposed)
        {
            return;
        }

        _disposed = true;
        _wakeSignal.Set();
        _workerThread.Join(500);
        _wakeSignal.Dispose();
    }
}
