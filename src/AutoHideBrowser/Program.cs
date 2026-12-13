using System.Windows.Forms;

namespace AutoHideBrowser;

internal static class Program
{
    [STAThread]
    private static void Main()
    {
        using var singleInstanceMutex = new Mutex(initiallyOwned: true, "AutoHideBrowser_SingleInstance_Mutex", out bool createdNew);
        if (!createdNew)
        {
            return;
        }

        NativeMethods.SetProcessDpiAwarenessContext(NativeMethods.DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        Application.SetHighDpiMode(HighDpiMode.PerMonitorV2);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);

        using var context = new TrayApplicationContext();

        AppDomain.CurrentDomain.ProcessExit += (_, _) => context.Dispose();
        Application.ApplicationExit += (_, _) => context.Dispose();

        Application.Run(context);
    }
}
