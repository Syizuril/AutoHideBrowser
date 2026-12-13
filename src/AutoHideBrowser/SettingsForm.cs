using System.Drawing;
using System.Windows.Forms;

namespace AutoHideBrowser;

internal sealed class SettingsForm : Form
{
    private readonly AppSettings _workingCopy;
    private readonly CheckBox _chkEnabled;
    private readonly CheckBox _chkAutoHideTop;
    private readonly CheckBox _chkAutoHideLeft;
    private readonly CheckBox _chkHideEdgeBorders;
    private readonly CheckBox _chkHideRoundedCorners;
    private readonly CheckBox _chkSmoothAnim;
    private readonly CheckBox _chkAutoDetect;
    private readonly NumericUpDown _numManualTop;
    private readonly NumericUpDown _numManualLeft;
    private readonly NumericUpDown _numCornerTrim;
    private readonly NumericUpDown _numMinRightBleed;
    private readonly NumericUpDown _numMinBottomBleed;
    private readonly NumericUpDown _numTaskbarApproach;
    private readonly NumericUpDown _numTriggerPx;
    private readonly NumericUpDown _numHideDelayMs;
    private readonly NumericUpDown _numTopExtraPx;
    private readonly NumericUpDown _numLeftKeepPx;
    private readonly NumericUpDown _numBottomMarginPx;
    private readonly NumericUpDown _numAnimMs;
    private readonly TextBox _txtProcesses;

    public AppSettings UpdatedSettings => _workingCopy;

    public SettingsForm(AppSettings currentSettings, int? liveTopPx, int? liveLeftPx, int? liveRightPx, int? liveBottomPx)
    {
        _workingCopy = currentSettings.Clone();

        Text = "AutoHideBrowser Settings";
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        MinimizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        AutoScaleMode = AutoScaleMode.Dpi;
        ClientSize = new Size(490, 705);
        Font = new Font("Segoe UI", 9.5f);

        var mainLayout = new TableLayoutPanel
        {
            Dock = DockStyle.Fill,
            Padding = new Padding(14),
            ColumnCount = 2,
            AutoScroll = true
        };
        mainLayout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 62f));
        mainLayout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 38f));

        int row = 0;

        string liveInfo =
            $"Live detected chrome — Top: {(liveTopPx.HasValue ? $"{liveTopPx} px" : "N/A")}, " +
            $"Left: {(liveLeftPx.HasValue ? $"{liveLeftPx} px" : "N/A")}, " +
            $"Right: {(liveRightPx.HasValue ? $"{liveRightPx} px" : "N/A")}, " +
            $"Bottom: {(liveBottomPx.HasValue ? $"{liveBottomPx} px" : "N/A")}";
        var lblLive = new Label
        {
            Text = liveInfo,
            AutoSize = true,
            ForeColor = Color.FromArgb(0, 102, 204),
            Margin = new Padding(0, 0, 0, 10)
        };
        mainLayout.Controls.Add(lblLive, 0, row);
        mainLayout.SetColumnSpan(lblLive, 2);
        row++;

        _chkEnabled = AddCheckBox(mainLayout, ref row, "Enable AutoHideBrowser (Ctrl+Alt+H)", _workingCopy.Enabled);
        _chkAutoHideTop = AddCheckBox(mainLayout, ref row, "Auto-Hide Top Bar (Address Bar + Min/Max/Close)", _workingCopy.AutoHideTop);
        _chkAutoHideLeft = AddCheckBox(mainLayout, ref row, "Auto-Hide Left Bar (Vertical Tabs)", _workingCopy.AutoHideLeft);
        _chkHideEdgeBorders = AddCheckBox(mainLayout, ref row, "Hide Right & Bottom Edge Borders", _workingCopy.HideEdgeBorders);
        _chkHideRoundedCorners = AddCheckBox(mainLayout, ref row, "Hide Rounded Corners (Edge Viewport & DWM)", _workingCopy.HideRoundedCorners);
        _chkSmoothAnim = AddCheckBox(mainLayout, ref row, "Smooth Slide Animation", _workingCopy.SmoothAnimation);
        _chkAutoDetect = AddCheckBox(mainLayout, ref row, "Auto-Detect Bar Size via UI Automation", _workingCopy.AutoDetectChromeSize);

        _numAnimMs = AddNumericRow(mainLayout, ref row, "Animation Duration (ms):", _workingCopy.AnimationDurationMs, 40, 600);
        _numTriggerPx = AddNumericRow(mainLayout, ref row, "Hover Edge Sensitivity (px):", _workingCopy.HoverTriggerPx, 1, 24);
        _numHideDelayMs = AddNumericRow(mainLayout, ref row, "Auto-Hide Delay (ms):", _workingCopy.HideDelayMs, 50, 3000);
        _numTopExtraPx = AddNumericRow(mainLayout, ref row, "Top Bar Keep-Open Margin (px):", _workingCopy.TopKeepOpenExtraPx, 0, 150);
        _numLeftKeepPx = AddNumericRow(mainLayout, ref row, "Vertical Tabs Expanded Zone (px):", _workingCopy.LeftExpandedKeepOpenPx, 120, 600);
        _numCornerTrim = AddNumericRow(mainLayout, ref row, "Rounded Corner Trim (px, 0=Auto):", _workingCopy.RoundedCornerTrimPx, 0, 24);
        _numMinRightBleed = AddNumericRow(mainLayout, ref row, "Min Right Border Trim (px):", _workingCopy.MinRightBorderBleedPx, 0, 40);
        _numMinBottomBleed = AddNumericRow(mainLayout, ref row, "Min Bottom Border Trim (px):", _workingCopy.MinBottomBorderBleedPx, 0, 40);
        _numTaskbarApproach = AddNumericRow(mainLayout, ref row, "Taskbar Hover Approach (px):", _workingCopy.TaskbarHoverApproachPx, 2, 24);
        _numBottomMarginPx = AddNumericRow(mainLayout, ref row, "Bottom Taskbar Margin (px):", _workingCopy.BottomTaskbarMarginPx, 0, 24);
        _numManualTop = AddNumericRow(mainLayout, ref row, "Manual Top Offset (px, 0=Auto):", _workingCopy.ManualTopOffsetPx, 0, 300);
        _numManualLeft = AddNumericRow(mainLayout, ref row, "Manual Left Offset (px, 0=Auto):", _workingCopy.ManualLeftOffsetPx, 0, 200);

        var lblProc = new Label
        {
            Text = "Target Processes (comma-separated):",
            AutoSize = true,
            Anchor = AnchorStyles.Left,
            Margin = new Padding(0, 8, 8, 4)
        };
        _txtProcesses = new TextBox
        {
            Text = string.Join(", ", _workingCopy.TargetProcesses),
            Dock = DockStyle.Fill,
            Margin = new Padding(0, 6, 0, 4)
        };
        mainLayout.Controls.Add(lblProc, 0, row);
        mainLayout.Controls.Add(_txtProcesses, 1, row);
        row++;

        var btnPanel = new FlowLayoutPanel
        {
            FlowDirection = FlowDirection.RightToLeft,
            Dock = DockStyle.Bottom,
            Height = 46,
            Padding = new Padding(12, 8, 12, 8)
        };

        var btnSave = new Button { Text = "Save", DialogResult = DialogResult.OK, Width = 88, Height = 28 };
        var btnCancel = new Button { Text = "Cancel", DialogResult = DialogResult.Cancel, Width = 88, Height = 28 };
        btnSave.Click += (_, _) => ApplyFormValues();

        btnPanel.Controls.Add(btnCancel);
        btnPanel.Controls.Add(btnSave);

        Controls.Add(mainLayout);
        Controls.Add(btnPanel);
        AcceptButton = btnSave;
        CancelButton = btnCancel;
    }

    private static CheckBox AddCheckBox(TableLayoutPanel layout, ref int row, string text, bool checkedValue)
    {
        var chk = new CheckBox
        {
            Text = text,
            Checked = checkedValue,
            AutoSize = true,
            Margin = new Padding(0, 3, 0, 3)
        };
        layout.Controls.Add(chk, 0, row);
        layout.SetColumnSpan(chk, 2);
        row++;
        return chk;
    }

    private static NumericUpDown AddNumericRow(
        TableLayoutPanel layout,
        ref int row,
        string labelText,
        int value,
        int min,
        int max)
    {
        var lbl = new Label
        {
            Text = labelText,
            AutoSize = true,
            Anchor = AnchorStyles.Left,
            Margin = new Padding(0, 6, 8, 4)
        };
        var num = new NumericUpDown
        {
            Minimum = min,
            Maximum = max,
            Value = Math.Clamp(value, min, max),
            Dock = DockStyle.Fill,
            Margin = new Padding(0, 4, 0, 4)
        };
        layout.Controls.Add(lbl, 0, row);
        layout.Controls.Add(num, 1, row);
        row++;
        return num;
    }

    private void ApplyFormValues()
    {
        _workingCopy.Enabled = _chkEnabled.Checked;
        _workingCopy.AutoHideTop = _chkAutoHideTop.Checked;
        _workingCopy.AutoHideLeft = _chkAutoHideLeft.Checked;
        _workingCopy.HideEdgeBorders = _chkHideEdgeBorders.Checked;
        _workingCopy.HideRoundedCorners = _chkHideRoundedCorners.Checked;
        _workingCopy.SmoothAnimation = _chkSmoothAnim.Checked;
        _workingCopy.AutoDetectChromeSize = _chkAutoDetect.Checked;
        _workingCopy.AnimationDurationMs = (int)_numAnimMs.Value;
        _workingCopy.HoverTriggerPx = (int)_numTriggerPx.Value;
        _workingCopy.HideDelayMs = (int)_numHideDelayMs.Value;
        _workingCopy.TopKeepOpenExtraPx = (int)_numTopExtraPx.Value;
        _workingCopy.LeftExpandedKeepOpenPx = (int)_numLeftKeepPx.Value;
        _workingCopy.RoundedCornerTrimPx = (int)_numCornerTrim.Value;
        _workingCopy.MinRightBorderBleedPx = (int)_numMinRightBleed.Value;
        _workingCopy.MinBottomBorderBleedPx = (int)_numMinBottomBleed.Value;
        _workingCopy.TaskbarHoverApproachPx = (int)_numTaskbarApproach.Value;
        _workingCopy.BottomTaskbarMarginPx = (int)_numBottomMarginPx.Value;
        _workingCopy.ManualTopOffsetPx = (int)_numManualTop.Value;
        _workingCopy.ManualLeftOffsetPx = (int)_numManualLeft.Value;
        _workingCopy.TargetProcesses = _txtProcesses.Text
            .Split(',', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
        _workingCopy.Normalize();
    }
}
