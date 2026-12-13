using System.IO;
using System.Text.Json;

namespace AutoHideBrowser;

public sealed class AppSettings
{
    public bool Enabled { get; set; } = true;
    public bool AutoHideTop { get; set; } = true;
    public bool AutoHideLeft { get; set; } = true;
    public bool HideEdgeBorders { get; set; } = true;
    public bool HideRoundedCorners { get; set; } = true;
    public int RoundedCornerTrimPx { get; set; } = 0;
    public bool SmoothAnimation { get; set; } = true;
    public int AnimationDurationMs { get; set; } = 140;
    public bool AutoDetectChromeSize { get; set; } = true;
    public int ManualTopOffsetPx { get; set; } = 0;
    public int ManualLeftOffsetPx { get; set; } = 0;
    public int MinRightBorderBleedPx { get; set; } = 2;
    public int MinBottomBorderBleedPx { get; set; } = 2;
    public int TaskbarHoverApproachPx { get; set; } = 8;
    public int HoverTriggerPx { get; set; } = 3;
    public int HideDelayMs { get; set; } = 350;
    public int TopKeepOpenExtraPx { get; set; } = 28;
    public int LeftExpandedKeepOpenPx { get; set; } = 280;
    public int BottomTaskbarMarginPx { get; set; } = 2;
    public string[] TargetProcesses { get; set; } = ["msedge"];

    private static readonly JsonSerializerOptions JsonOptions = new()
    {
        WriteIndented = true
    };

    public static string SettingsDirectory =>
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), "AutoHideBrowser");

    public static string SettingsFilePath => Path.Combine(SettingsDirectory, "settings.json");

    public static AppSettings Load()
    {
        try
        {
            if (File.Exists(SettingsFilePath))
            {
                string json = File.ReadAllText(SettingsFilePath);
                AppSettings? loaded = JsonSerializer.Deserialize<AppSettings>(json, JsonOptions);
                if (loaded is not null)
                {
                    loaded.Normalize();
                    return loaded;
                }
            }
        }
        catch
        {
            // Fall back to defaults on corrupted or unreadable settings file.
        }

        var defaults = new AppSettings();
        defaults.Save();
        return defaults;
    }

    public void Save()
    {
        try
        {
            Normalize();
            Directory.CreateDirectory(SettingsDirectory);
            string json = JsonSerializer.Serialize(this, JsonOptions);
            File.WriteAllText(SettingsFilePath, json);
        }
        catch
        {
            // Ignore disk write errors silently so tray app never crashes.
        }
    }

    public void Normalize()
    {
        AnimationDurationMs = Math.Clamp(AnimationDurationMs, 40, 600);
        ManualTopOffsetPx = Math.Clamp(ManualTopOffsetPx, 0, 300);
        ManualLeftOffsetPx = Math.Clamp(ManualLeftOffsetPx, 0, 200);
        RoundedCornerTrimPx = Math.Clamp(RoundedCornerTrimPx, 0, 24);
        MinRightBorderBleedPx = Math.Clamp(MinRightBorderBleedPx, 0, 40);
        MinBottomBorderBleedPx = Math.Clamp(MinBottomBorderBleedPx, 0, 40);
        TaskbarHoverApproachPx = Math.Clamp(TaskbarHoverApproachPx, 2, 24);
        HoverTriggerPx = Math.Clamp(HoverTriggerPx, 1, 24);
        HideDelayMs = Math.Clamp(HideDelayMs, 50, 3000);
        TopKeepOpenExtraPx = Math.Clamp(TopKeepOpenExtraPx, 0, 150);
        LeftExpandedKeepOpenPx = Math.Clamp(LeftExpandedKeepOpenPx, 120, 600);
        BottomTaskbarMarginPx = Math.Clamp(BottomTaskbarMarginPx, 0, 24);

        if (TargetProcesses is null || TargetProcesses.Length == 0)
        {
            TargetProcesses = ["msedge"];
        }
        else
        {
            TargetProcesses = TargetProcesses
                .Select(p => p.Trim().Replace(".exe", "", StringComparison.OrdinalIgnoreCase))
                .Where(p => !string.IsNullOrWhiteSpace(p))
                .Distinct(StringComparer.OrdinalIgnoreCase)
                .ToArray();

            if (TargetProcesses.Length == 0)
            {
                TargetProcesses = ["msedge"];
            }
        }
    }

    public AppSettings Clone() => new()
    {
        Enabled = Enabled,
        AutoHideTop = AutoHideTop,
        AutoHideLeft = AutoHideLeft,
        HideEdgeBorders = HideEdgeBorders,
        HideRoundedCorners = HideRoundedCorners,
        RoundedCornerTrimPx = RoundedCornerTrimPx,
        SmoothAnimation = SmoothAnimation,
        AnimationDurationMs = AnimationDurationMs,
        AutoDetectChromeSize = AutoDetectChromeSize,
        ManualTopOffsetPx = ManualTopOffsetPx,
        ManualLeftOffsetPx = ManualLeftOffsetPx,
        MinRightBorderBleedPx = MinRightBorderBleedPx,
        MinBottomBorderBleedPx = MinBottomBorderBleedPx,
        TaskbarHoverApproachPx = TaskbarHoverApproachPx,
        HoverTriggerPx = HoverTriggerPx,
        HideDelayMs = HideDelayMs,
        TopKeepOpenExtraPx = TopKeepOpenExtraPx,
        LeftExpandedKeepOpenPx = LeftExpandedKeepOpenPx,
        BottomTaskbarMarginPx = BottomTaskbarMarginPx,
        TargetProcesses = TargetProcesses.ToArray()
    };
}
