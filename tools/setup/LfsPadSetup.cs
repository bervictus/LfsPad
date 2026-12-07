using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;
using Microsoft.Win32;

namespace LfsPadSetup
{
    internal static class Ui
    {
        internal static bool English = System.Globalization.CultureInfo.CurrentUICulture.TwoLetterISOLanguageName != "tr";
        internal static string T(string tr, string en) { return English ? en : tr; }

        internal static string VersionText
        {
            get
            {
                try
                {
                    object[] attrs = Assembly.GetExecutingAssembly().GetCustomAttributes(
                        typeof(AssemblyInformationalVersionAttribute), false);
                    if (attrs != null && attrs.Length > 0)
                    {
                        var attr = attrs[0] as AssemblyInformationalVersionAttribute;
                        if (attr != null && !String.IsNullOrEmpty(attr.InformationalVersion))
                            return attr.InformationalVersion;
                    }
                }
                catch { }
                return Application.ProductVersion;
            }
        }
    }

    internal static class Program
    {
        [DllImport("user32.dll")]
        private static extern bool SetProcessDPIAware();

        [STAThread]
        private static void Main()
        {
            try { SetProcessDPIAware(); } catch { }
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            bool firstInstance;
            using (var instance = new Mutex(true, @"Local\LfsPadSetup", out firstInstance))
            {
                if (!firstInstance)
                {
                    MessageBox.Show(Ui.T("Bir LfsPad kurulum penceresi zaten açık.", "LfsPad Setup is already open."), "LfsPad");
                    return;
                }
                try
                {
                    Application.Run(new SetupWindow());
                }
                finally
                {
                    instance.ReleaseMutex();
                }
            }
        }
    }

    internal static class DrawUtil
    {
        internal static GraphicsPath RoundedRect(RectangleF bounds, float radius)
        {
            var path = new GraphicsPath();
            float d = radius * 2f;
            if (d <= 0.1f)
            {
                path.AddRectangle(bounds);
                return path;
            }
            if (d > bounds.Width) d = bounds.Width;
            if (d > bounds.Height) d = bounds.Height;
            path.AddArc(bounds.X, bounds.Y, d, d, 180f, 90f);
            path.AddArc(bounds.Right - d, bounds.Y, d, d, 270f, 90f);
            path.AddArc(bounds.Right - d, bounds.Bottom - d, d, d, 0f, 90f);
            path.AddArc(bounds.X, bounds.Bottom - d, d, d, 90f, 90f);
            path.CloseFigure();
            return path;
        }

        internal static void DrawLfsPadEmblem(Graphics g, float x, float y, float size)
        {
            g.SmoothingMode = SmoothingMode.AntiAlias;
            float s = size / 168f;
            var box = new RectangleF(x + 2f * s, y + 2f * s, size - 4f * s, size - 4f * s);
            using (var bgPath = RoundedRect(box, 26f * s))
            using (var bgBrush = new LinearGradientBrush(box, Color.FromArgb(18, 30, 46), Color.FromArgb(11, 18, 28), LinearGradientMode.ForwardDiagonal))
            using (var borderPen = new Pen(Color.FromArgb(65, 255, 196), Math.Max(1.5f, 6f * s)))
            {
                g.FillPath(bgBrush, bgPath);
                g.DrawPath(borderPen, bgPath);
            }

            PointF[] pts = new PointF[]
            {
                new PointF(x + 44f * s, y + 66f * s),
                new PointF(x + 48f * s, y + 51f * s),
                new PointF(x + 68f * s, y + 46f * s),
                new PointF(x + 100f * s, y + 46f * s),
                new PointF(x + 120f * s, y + 51f * s),
                new PointF(x + 124f * s, y + 66f * s),
                new PointF(x + 134f * s, y + 107f * s),
                new PointF(x + 127f * s, y + 123f * s),
                new PointF(x + 113f * s, y + 121f * s),
                new PointF(x + 100f * s, y + 112f * s),
                new PointF(x + 84f * s, y + 108f * s),
                new PointF(x + 68f * s, y + 112f * s),
                new PointF(x + 55f * s, y + 121f * s),
                new PointF(x + 41f * s, y + 123f * s),
                new PointF(x + 34f * s, y + 107f * s)
            };
            using (var padPath = new GraphicsPath())
            {
                padPath.AddClosedCurve(pts, 0.32f);
                var padRect = new RectangleF(x + 30f * s, y + 42f * s, 108f * s, 86f * s);
                using (var padBrush = new LinearGradientBrush(padRect, Color.FromArgb(34, 54, 80), Color.FromArgb(17, 28, 43), LinearGradientMode.Vertical))
                using (var padPen = new Pen(Color.FromArgb(148, 174, 204), Math.Max(1.0f, 3.6f * s)))
                {
                    g.FillPath(padBrush, padPath);
                    g.DrawPath(padPen, padPath);
                }
            }

            using (var darkBrush = new SolidBrush(Color.FromArgb(11, 18, 28)))
            using (var mintBrush = new SolidBrush(Color.FromArgb(65, 255, 196)))
            using (var mintPen = new Pen(Color.FromArgb(65, 255, 196), Math.Max(1.0f, 2.8f * s)))
            using (var dpBrush = new SolidBrush(Color.FromArgb(196, 210, 218)))
            using (var rsPen = new Pen(Color.FromArgb(126, 151, 180), Math.Max(1.0f, 2.4f * s)))
            {
                float lsR = 10.2f * s;
                float lsX = x + 59f * s;
                float lsY = y + 73f * s;
                g.FillEllipse(darkBrush, lsX - lsR, lsY - lsR, 2f * lsR, 2f * lsR);
                g.DrawEllipse(mintPen, lsX - lsR, lsY - lsR, 2f * lsR, 2f * lsR);
                float dotR = 4.2f * s;
                g.FillEllipse(mintBrush, lsX - dotR, lsY - dotR, 2f * dotR, 2f * dotR);

                g.FillRectangle(dpBrush, x + 65f * s, y + 90.5f * s, 16f * s, 5.2f * s);
                g.FillRectangle(dpBrush, x + 70.4f * s, y + 85.1f * s, 5.2f * s, 16f * s);

                float rsR = 8f * s;
                float rsX = x + 99f * s;
                float rsY = y + 95.5f * s;
                g.FillEllipse(darkBrush, rsX - rsR, rsY - rsR, 2f * rsR, 2f * rsR);
                g.DrawEllipse(rsPen, rsX - rsR, rsY - rsR, 2f * rsR, 2f * rsR);

                float abR = 4.6f * s;
                DrawDot(g, x + 108f * s, y + 64f * s, abR, Color.FromArgb(218, 255, 87));
                DrawDot(g, x + 117.5f * s, y + 73.5f * s, abR, Color.FromArgb(210, 98, 32));
                DrawDot(g, x + 108f * s, y + 83f * s, abR, Color.FromArgb(65, 255, 196));
                DrawDot(g, x + 98.5f * s, y + 73.5f * s, abR, Color.FromArgb(104, 168, 255));
            }
        }

        private static void DrawDot(Graphics g, float cx, float cy, float r, Color c)
        {
            using (var b = new SolidBrush(c))
                g.FillEllipse(b, cx - r, cy - r, 2f * r, 2f * r);
        }
    }

    internal enum WizardButtonKind { Primary, Secondary, DangerOutline, SidebarToggle }

    internal sealed class WizardButton : Control, IButtonControl
    {
        private bool hovered;
        private bool pressed;
        private bool isDefault;
        private bool activeToggle;
        private DialogResult dialogResult = DialogResult.None;
        private WizardButtonKind kind = WizardButtonKind.Secondary;

        internal WizardButtonKind Kind
        {
            get { return kind; }
            set { kind = value; Invalidate(); }
        }

        internal bool ActiveToggle
        {
            get { return activeToggle; }
            set { activeToggle = value; Invalidate(); }
        }

        public DialogResult DialogResult
        {
            get { return dialogResult; }
            set { dialogResult = value; }
        }

        public void NotifyDefault(bool value)
        {
            if (isDefault != value)
            {
                isDefault = value;
                Invalidate();
            }
        }

        public void PerformClick()
        {
            if (Enabled && Visible)
                OnClick(EventArgs.Empty);
        }

        internal WizardButton()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer |
                     ControlStyles.ResizeRedraw | ControlStyles.UserPaint | ControlStyles.SupportsTransparentBackColor, true);
            BackColor = Color.Transparent;
            Cursor = Cursors.Hand;
            Size = new Size(94, 34);
            Font = new Font("Segoe UI", 9.25f, FontStyle.Regular);
        }

        protected override bool IsInputKey(Keys keyData)
        {
            if (keyData == Keys.Space || keyData == Keys.Return)
                return true;
            return base.IsInputKey(keyData);
        }

        protected override void OnKeyDown(KeyEventArgs e)
        {
            base.OnKeyDown(e);
            if (e.KeyCode == Keys.Space || e.KeyCode == Keys.Return)
            {
                pressed = true;
                Invalidate();
            }
        }

        protected override void OnKeyUp(KeyEventArgs e)
        {
            base.OnKeyUp(e);
            if (pressed && (e.KeyCode == Keys.Space || e.KeyCode == Keys.Return))
            {
                pressed = false;
                Invalidate();
                PerformClick();
            }
        }

        protected override void OnMouseEnter(EventArgs e) { base.OnMouseEnter(e); hovered = true; Invalidate(); }
        protected override void OnMouseLeave(EventArgs e) { base.OnMouseLeave(e); hovered = false; pressed = false; Invalidate(); }
        protected override void OnMouseDown(MouseEventArgs e)
        {
            base.OnMouseDown(e);
            if (e.Button == MouseButtons.Left) { pressed = true; Invalidate(); }
        }
        protected override void OnMouseUp(MouseEventArgs e)
        {
            base.OnMouseUp(e);
            if (pressed) { pressed = false; Invalidate(); }
        }
        protected override void OnEnabledChanged(EventArgs e)
        {
            base.OnEnabledChanged(e);
            Cursor = Enabled ? Cursors.Hand : Cursors.Default;
            Invalidate();
        }
        protected override void OnGotFocus(EventArgs e) { base.OnGotFocus(e); Invalidate(); }
        protected override void OnLostFocus(EventArgs e) { base.OnLostFocus(e); pressed = false; Invalidate(); }

        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.ClearTypeGridFit;

            Color bg;
            Color border;
            Color fg;

            if (kind == WizardButtonKind.Primary)
            {
                if (!Enabled)
                {
                    bg = Color.FromArgb(199, 214, 218);
                    border = bg;
                    fg = Color.FromArgb(245, 248, 250);
                }
                else if (pressed)
                {
                    bg = Color.FromArgb(17, 94, 89);
                    border = bg;
                    fg = Color.White;
                }
                else if (hovered)
                {
                    bg = Color.FromArgb(13, 148, 136);
                    border = bg;
                    fg = Color.White;
                }
                else
                {
                    bg = Color.FromArgb(15, 118, 110);
                    border = bg;
                    fg = Color.White;
                }
            }
            else if (kind == WizardButtonKind.DangerOutline)
            {
                if (!Enabled)
                {
                    bg = Color.FromArgb(248, 250, 252);
                    border = Color.FromArgb(226, 232, 240);
                    fg = Color.FromArgb(148, 163, 184);
                }
                else if (pressed)
                {
                    bg = Color.FromArgb(254, 226, 226);
                    border = Color.FromArgb(239, 68, 68);
                    fg = Color.FromArgb(185, 28, 28);
                }
                else if (hovered)
                {
                    bg = Color.FromArgb(254, 242, 242);
                    border = Color.FromArgb(248, 113, 113);
                    fg = Color.FromArgb(185, 28, 28);
                }
                else
                {
                    bg = Color.White;
                    border = Color.FromArgb(252, 165, 165);
                    fg = Color.FromArgb(220, 38, 38);
                }
            }
            else if (kind == WizardButtonKind.SidebarToggle)
            {
                if (!Enabled)
                {
                    bg = Color.FromArgb(20, 32, 48);
                    border = Color.FromArgb(40, 58, 80);
                    fg = Color.FromArgb(110, 132, 156);
                }
                else if (activeToggle)
                {
                    bg = Color.FromArgb(26, 54, 70);
                    border = Color.FromArgb(65, 255, 196);
                    fg = Color.FromArgb(184, 255, 240);
                }
                else if (hovered)
                {
                    bg = Color.FromArgb(28, 44, 66);
                    border = Color.FromArgb(72, 102, 136);
                    fg = Color.FromArgb(226, 238, 248);
                }
                else
                {
                    bg = Color.FromArgb(16, 27, 42);
                    border = Color.FromArgb(46, 68, 94);
                    fg = Color.FromArgb(156, 179, 202);
                }
            }
            else
            {
                if (!Enabled)
                {
                    bg = Color.FromArgb(248, 250, 252);
                    border = Color.FromArgb(226, 232, 240);
                    fg = Color.FromArgb(148, 163, 184);
                }
                else if (pressed)
                {
                    bg = Color.FromArgb(226, 232, 240);
                    border = Color.FromArgb(148, 163, 184);
                    fg = Color.FromArgb(15, 23, 42);
                }
                else if (hovered)
                {
                    bg = Color.FromArgb(241, 245, 249);
                    border = Color.FromArgb(148, 163, 184);
                    fg = Color.FromArgb(15, 23, 42);
                }
                else
                {
                    bg = Color.White;
                    border = Color.FromArgb(203, 213, 225);
                    fg = Color.FromArgb(30, 41, 59);
                }
            }

            var rect = new RectangleF(0.5f, 0.5f, Width - 1f, Height - 1f);
            const float radius = 6f;
            using (var path = DrawUtil.RoundedRect(rect, radius))
            using (var bgBrush = new SolidBrush(bg))
            using (var pen = new Pen(border, isDefault && Enabled && kind == WizardButtonKind.Primary ? 1.5f : 1f))
            {
                g.FillPath(bgBrush, path);
                if (kind != WizardButtonKind.Primary || isDefault)
                    g.DrawPath(pen, path);
            }

            if (Focused && ShowFocusCues)
            {
                var focusRect = new RectangleF(2.5f, 2.5f, Width - 5f, Height - 5f);
                Color focusCol = kind == WizardButtonKind.Primary
                    ? Color.FromArgb(160, 255, 255, 255)
                    : (kind == WizardButtonKind.SidebarToggle ? Color.FromArgb(140, 65, 255, 196) : Color.FromArgb(13, 148, 136));
                using (var fPath = DrawUtil.RoundedRect(focusRect, 4.5f))
                using (var fPen = new Pen(focusCol, 1.2f))
                {
                    fPen.DashStyle = DashStyle.Dot;
                    g.DrawPath(fPen, fPath);
                }
            }

            var fontStyle = (kind == WizardButtonKind.Primary || activeToggle) ? FontStyle.Bold : FontStyle.Regular;
            using (var f = new Font(Font.FontFamily, Font.Size, fontStyle))
            {
                TextRenderer.DrawText(g, Text, f, new Rectangle(0, 0, Width, Height), fg,
                    TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPrefix | TextFormatFlags.EndEllipsis);
            }
        }
    }

    internal sealed class ModernProgressBar : Control
    {
        private readonly System.Windows.Forms.Timer timer = new System.Windows.Forms.Timer();
        private float phase;

        internal ModernProgressBar()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer |
                     ControlStyles.ResizeRedraw | ControlStyles.UserPaint, true);
            Size = new Size(440, 10);
            timer.Interval = 24;
            timer.Tick += delegate
            {
                phase += 0.022f;
                if (phase > 1.45f) phase = -0.45f;
                Invalidate();
            };
        }

        protected override void OnVisibleChanged(EventArgs e)
        {
            base.OnVisibleChanged(e);
            if (Visible)
                timer.Start();
            else
                timer.Stop();
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing)
                timer.Dispose();
            base.Dispose(disposing);
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            var track = new RectangleF(0f, 0f, Width - 1f, Height - 1f);
            float r = track.Height / 2f;
            using (var path = DrawUtil.RoundedRect(track, r))
            using (var bg = new SolidBrush(Color.FromArgb(226, 232, 240)))
            {
                g.FillPath(bg, path);
                g.SetClip(path);
                float segW = Math.Max(70f, Width * 0.34f);
                float x = phase * (Width + segW) - segW;
                var bar = new RectangleF(x, 0f, segW, Height);
                using (var bPath = DrawUtil.RoundedRect(bar, r))
                using (var fill = new LinearGradientBrush(bar, Color.FromArgb(15, 118, 110), Color.FromArgb(65, 255, 196), LinearGradientMode.Horizontal))
                {
                    g.FillPath(fill, bPath);
                }
                g.ResetClip();
            }
        }
    }

    internal sealed class RoundedTextBoxHost : Panel
    {
        internal readonly TextBox Inner = new TextBox();

        internal RoundedTextBoxHost()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer |
                     ControlStyles.ResizeRedraw | ControlStyles.UserPaint, true);
            BackColor = Color.White;
            Padding = new Padding(10, 7, 10, 7);
            Inner.BorderStyle = BorderStyle.None;
            Inner.Dock = DockStyle.Fill;
            Inner.Font = new Font("Segoe UI", 9.5f);
            Inner.ForeColor = Color.FromArgb(15, 23, 42);
            Inner.BackColor = Color.White;
            Inner.GotFocus += delegate { Invalidate(); };
            Inner.LostFocus += delegate { Invalidate(); };
            Controls.Add(Inner);
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            var g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            var rect = new RectangleF(0.5f, 0.5f, Width - 1f, Height - 1f);
            Color border = Inner.Focused ? Color.FromArgb(15, 118, 110) : Color.FromArgb(203, 213, 225);
            using (var path = DrawUtil.RoundedRect(rect, 6f))
            using (var bg = new SolidBrush(Color.White))
            using (var pen = new Pen(border, Inner.Focused ? 1.5f : 1f))
            {
                g.FillPath(bg, path);
                g.DrawPath(pen, path);
            }
        }
    }

    internal sealed class DoubleBufferedPanel : Panel
    {
        internal DoubleBufferedPanel()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer |
                     ControlStyles.ResizeRedraw | ControlStyles.UserPaint, true);
        }
    }

    internal static class ModernFolderPicker
    {
        [ComImport]
        [Guid("DC1C5A9C-E88A-4dde-A5A1-60F82A20AEF7")]
        private class FileOpenDialogRCW { }

        [ComImport]
        [Guid("42f85136-db7e-439c-85f1-e4075d135fc8")]
        [InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        private interface IFileDialog
        {
            [PreserveSig] int Show(IntPtr parent);
            void SetFileTypes(uint cFileTypes, IntPtr rgFilterSpec);
            void SetFileTypeIndex(uint iFileType);
            void GetFileTypeIndex(out uint piFileType);
            void Advise(IntPtr pfde, out uint pdwCookie);
            void Unadvise(uint dwCookie);
            void SetOptions(uint fos);
            void GetOptions(out uint pfos);
            void SetDefaultFolder(IShellItem psi);
            void SetFolder(IShellItem psi);
            void GetFolder(out IShellItem ppsi);
            void GetCurrentSelection(out IShellItem ppsi);
            void SetFileName([MarshalAs(UnmanagedType.LPWStr)] string pszName);
            void GetFileName([MarshalAs(UnmanagedType.LPWStr)] out string pszName);
            void SetTitle([MarshalAs(UnmanagedType.LPWStr)] string pszTitle);
            void SetOkButtonLabel([MarshalAs(UnmanagedType.LPWStr)] string pszText);
            void SetFileNameLabel([MarshalAs(UnmanagedType.LPWStr)] string pszLabel);
            void GetResult(out IShellItem ppsi);
            void AddPlace(IShellItem psi, int fdap);
            void SetDefaultExtension([MarshalAs(UnmanagedType.LPWStr)] string pszDefaultExtension);
            void Close(int hr);
            void SetClientGuid(ref Guid guid);
            void ClearClientData();
            void SetFilter(IntPtr pFilter);
        }

        [ComImport]
        [Guid("43826D1E-E718-42EE-BC55-A1E261C37BFE")]
        [InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
        private interface IShellItem
        {
            void BindToHandler(IntPtr pbc, ref Guid bhid, ref Guid riid, out IntPtr ppv);
            void GetParent(out IShellItem ppsi);
            void GetDisplayName(uint sigdnName, [MarshalAs(UnmanagedType.LPWStr)] out string ppszName);
            void GetAttributes(uint sfgaoMask, out uint psfgaoAttribs);
            void Compare(IShellItem psi, uint hint, out int piOrder);
        }

        [DllImport("shell32.dll", CharSet = CharSet.Unicode, PreserveSig = true)]
        private static extern int SHCreateItemFromParsingName(string pszPath, IntPtr pbc, ref Guid riid, out IShellItem ppv);

        internal static string PickFolder(IWin32Window owner, string title, string initialFolder)
        {
            IFileDialog dialog = null;
            IShellItem initialItem = null;
            IShellItem resultItem = null;
            try
            {
                dialog = (IFileDialog)new FileOpenDialogRCW();
                uint options;
                dialog.GetOptions(out options);
                // FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST
                dialog.SetOptions(options | 0x00000020u | 0x00000040u | 0x00000800u);
                dialog.SetTitle(title);

                if (!String.IsNullOrWhiteSpace(initialFolder) && Directory.Exists(initialFolder))
                {
                    Guid shellItemGuid = new Guid("43826D1E-E718-42EE-BC55-A1E261C37BFE");
                    if (SHCreateItemFromParsingName(initialFolder, IntPtr.Zero, ref shellItemGuid, out initialItem) == 0 && initialItem != null)
                        dialog.SetFolder(initialItem);
                }

                int hr = dialog.Show(owner != null ? owner.Handle : IntPtr.Zero);
                if (hr == 0)
                {
                    dialog.GetResult(out resultItem);
                    if (resultItem != null)
                    {
                        string path;
                        resultItem.GetDisplayName(0x80058000u, out path); // SIGDN_FILESYSPATH
                        return path;
                    }
                    return null;
                }
                // User cancelled (ERROR_CANCELLED = 0x800704C7)
                if (hr == unchecked((int)0x800704C7))
                    return null;
            }
            catch { }
            finally
            {
                if (resultItem != null) Marshal.ReleaseComObject(resultItem);
                if (initialItem != null) Marshal.ReleaseComObject(initialItem);
                if (dialog != null) Marshal.ReleaseComObject(dialog);
            }

            using (var fallback = new FolderBrowserDialog())
            {
                fallback.Description = title;
                fallback.ShowNewFolderButton = false;
                if (Directory.Exists(initialFolder))
                    fallback.SelectedPath = initialFolder;
                if (fallback.ShowDialog(owner) == DialogResult.OK)
                    return fallback.SelectedPath;
            }
            return null;
        }
    }

    internal sealed class SetupWindow : Form
    {
        private enum Page { Welcome, Folder, Working, Finished }

        private readonly DoubleBufferedPanel sidebar = new DoubleBufferedPanel();
        private readonly DoubleBufferedPanel rightPane = new DoubleBufferedPanel();
        private readonly DoubleBufferedPanel headerPanel = new DoubleBufferedPanel();
        private readonly DoubleBufferedPanel bodyPanel = new DoubleBufferedPanel();
        private readonly DoubleBufferedPanel footerPanel = new DoubleBufferedPanel();

        private readonly WizardButton langTr = new WizardButton { Kind = WizardButtonKind.SidebarToggle, Size = new Size(88, 28), Text = "Türkçe" };
        private readonly WizardButton langEn = new WizardButton { Kind = WizardButtonKind.SidebarToggle, Size = new Size(88, 28), Text = "English" };

        private readonly Label folderLabel = new Label { AutoSize = true };
        private readonly RoundedTextBoxHost folderHost = new RoundedTextBoxHost();
        private readonly WizardButton browse = new WizardButton { Kind = WizardButtonKind.Secondary, Size = new Size(100, 32) };
        private readonly WizardButton remove = new WizardButton { Kind = WizardButtonKind.DangerOutline, Size = new Size(168, 32) };
        private readonly WizardButton diagnose = new WizardButton { Kind = WizardButtonKind.Secondary, Size = new Size(168, 32) };
        private readonly ModernProgressBar progress = new ModernProgressBar();

        private readonly LinkLabel license = new LinkLabel { AutoSize = true };
        private readonly WizardButton back = new WizardButton { Kind = WizardButtonKind.Secondary, Size = new Size(90, 34) };
        private readonly WizardButton next = new WizardButton { Kind = WizardButtonKind.Primary, Size = new Size(106, 34) };
        private readonly WizardButton cancel = new WizardButton { Kind = WizardButtonKind.Secondary, Size = new Size(90, 34) };

        private Page page = Page.Welcome;
        private bool searching = true;
        private bool lastActionUninstall;
        private bool lastActionUpdate;
        private string detectedFolder;
        private string verifiedBuildVersion;
        private bool verifiedHashChecked;
        private int probeSequence;
        private string finishedMessage = "";
        private string workingHeadline = "";
        private string headerTitleText = "";
        private string headerSubtitleText = "";

        internal SetupWindow()
        {
            Font = new Font("Segoe UI", 9.5f);
            ClientSize = new Size(740, 476);
            BackColor = Color.White;
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            StartPosition = FormStartPosition.CenterScreen;
            DoubleBuffered = true;

            try
            {
                string exePath = Assembly.GetExecutingAssembly().Location;
                if (String.IsNullOrEmpty(exePath))
                    exePath = Application.ExecutablePath;
                Icon exeIcon = Icon.ExtractAssociatedIcon(exePath);
                if (exeIcon != null) Icon = exeIcon;
            }
            catch { }

            sidebar.Dock = DockStyle.Left;
            sidebar.Width = 226;
            sidebar.Paint += PaintSidebar;
            Controls.Add(sidebar);

            langTr.Location = new Point(20, 412);
            langEn.Location = new Point(116, 412);
            sidebar.Controls.Add(langTr);
            sidebar.Controls.Add(langEn);

            rightPane.Dock = DockStyle.Fill;
            rightPane.BackColor = Color.White;
            Controls.Add(rightPane);
            rightPane.BringToFront();

            headerPanel.Dock = DockStyle.Top;
            headerPanel.Height = 80;
            headerPanel.BackColor = Color.White;
            headerPanel.Paint += PaintHeader;
            rightPane.Controls.Add(headerPanel);

            footerPanel.Dock = DockStyle.Bottom;
            footerPanel.Height = 62;
            footerPanel.BackColor = Color.FromArgb(248, 250, 252);
            footerPanel.Paint += PaintFooter;
            rightPane.Controls.Add(footerPanel);

            bodyPanel.Dock = DockStyle.Fill;
            bodyPanel.BackColor = Color.White;
            bodyPanel.Paint += PaintBody;
            rightPane.Controls.Add(bodyPanel);
            bodyPanel.BringToFront();

            // Folder page controls
            folderLabel.Font = new Font("Segoe UI", 9.25f, FontStyle.Bold);
            folderLabel.ForeColor = Color.FromArgb(30, 41, 59);
            folderLabel.Location = new Point(28, 18);
            bodyPanel.Controls.Add(folderLabel);

            folderHost.Bounds = new Rectangle(28, 42, 348, 32);
            bodyPanel.Controls.Add(folderHost);
            browse.Location = new Point(386, 42);
            bodyPanel.Controls.Add(browse);

            remove.Location = new Point(28, 274);
            bodyPanel.Controls.Add(remove);
            diagnose.Location = new Point(206, 274);
            bodyPanel.Controls.Add(diagnose);

            // Working page controls
            progress.Bounds = new Rectangle(28, 134, 458, 10);
            bodyPanel.Controls.Add(progress);

            // Footer controls
            license.LinkColor = Color.FromArgb(15, 118, 110);
            license.ActiveLinkColor = Color.FromArgb(17, 94, 89);
            license.VisitedLinkColor = Color.FromArgb(15, 118, 110);
            license.LinkBehavior = LinkBehavior.HoverUnderline;
            license.Font = new Font("Segoe UI", 8.75f);
            license.Location = new Point(28, 22);
            footerPanel.Controls.Add(license);

            back.Location = new Point(176, 14);
            next.Location = new Point(274, 14);
            cancel.Location = new Point(390, 14);
            footerPanel.Controls.Add(back);
            footerPanel.Controls.Add(next);
            footerPanel.Controls.Add(cancel);

            AcceptButton = next;
            CancelButton = cancel;
            next.TabIndex = 0;
            back.TabIndex = 1;
            cancel.TabIndex = 2;
            langTr.TabStop = false;
            langEn.TabStop = false;

            langTr.Click += delegate { SetLanguage(false); };
            langEn.Click += delegate { SetLanguage(true); };
            browse.Click += delegate { ChooseFolder(); };
            next.Click += async delegate
            {
                if (page == Page.Welcome)
                {
                    page = Page.Folder;
                    RefreshActions();
                    folderHost.Inner.Focus();
                }
                else if (page == Page.Folder)
                {
                    await Apply(false);
                }
                else if (page == Page.Finished)
                {
                    Close();
                }
            };
            back.Click += delegate { page = Page.Welcome; RefreshActions(); };
            cancel.Click += delegate { Close(); };
            remove.Click += async delegate { await Apply(true); };
            diagnose.Click += delegate { ShowDiagnostics(); };
            folderHost.Inner.TextChanged += delegate
            {
                StartBuildProbe(folderHost.Inner.Text.Trim());
                RefreshActions();
            };
            license.LinkClicked += delegate { ShowLicenses(); };
            FormClosing += delegate(object sender, FormClosingEventArgs e)
            {
                if (page == Page.Working && e.CloseReason == CloseReason.UserClosing)
                    e.Cancel = true;
            };
            Shown += async delegate
            {
                string found = await Task.Run(() => FindGameFolder(Path.GetDirectoryName(Application.ExecutablePath)));
                if (IsDisposed)
                    return;
                searching = false;
                detectedFolder = found;
                if (folderHost.Inner.Text.Length == 0 && detectedFolder != null)
                    folderHost.Inner.Text = detectedFolder;
                else
                    StartBuildProbe(folderHost.Inner.Text.Trim());
                RefreshActions();
                if (page == Page.Welcome && next.CanFocus)
                    next.Focus();
            };

            RefreshActions();
        }

        private void SetLanguage(bool english)
        {
            if (Ui.English == english)
                return;
            Ui.English = english;
            RefreshActions();
        }

        private async void StartBuildProbe(string root)
        {
            int seq = ++probeSequence;
            verifiedBuildVersion = null;
            verifiedHashChecked = false;
            if (!HasGame(root))
            {
                RefreshActions();
                return;
            }
            RefreshActions();
            string detected = await Task.Run(() => DetectGameBuild(root));
            if (IsDisposed || seq != probeSequence)
                return;
            verifiedBuildVersion = detected;
            verifiedHashChecked = true;
            RefreshActions();
        }

        private static string DetectGameBuild(string root)
        {
            return LfsPadInstaller.DetectGameBuild(root);
        }

        private static bool HasGame(string root)
        {
            if (String.IsNullOrWhiteSpace(root))
                return false;
            try { return File.Exists(Path.Combine(root, "LFS.exe")); }
            catch (ArgumentException) { return false; }
        }

        private static bool HasInstallation(string root)
        {
            return File.Exists(Path.Combine(root, @"addons\LfsPad\installation.json"));
        }

        private static string FindGameFolder(string installerDirectory)
        {
            var paths = new List<string>();
            foreach (var game in Process.GetProcessesByName("LFS"))
                using (game)
                    try { paths.Add(Path.GetDirectoryName(game.MainModule.FileName)); }
                    catch (System.ComponentModel.Win32Exception) { }
                    catch (InvalidOperationException) { }

            paths.Add(Environment.CurrentDirectory);
            paths.Add(installerDirectory);
            foreach (var view in new[] { RegistryView.Registry64, RegistryView.Registry32 })
                foreach (var hive in new[] { RegistryHive.CurrentUser, RegistryHive.LocalMachine })
                    AddRegisteredFolders(paths, hive, view);

            paths.Add(Path.Combine(Path.GetPathRoot(Environment.SystemDirectory), "LFS"));
            foreach (var folderType in new[] { Environment.SpecialFolder.ProgramFiles, Environment.SpecialFolder.ProgramFilesX86,
                                               Environment.SpecialFolder.LocalApplicationData, Environment.SpecialFolder.MyDocuments,
                                               Environment.SpecialFolder.DesktopDirectory, Environment.SpecialFolder.UserProfile })
            {
                var parent = Environment.GetFolderPath(folderType);
                if (parent.Length == 0)
                    continue;
                paths.Add(Path.Combine(parent, "LFS"));
                paths.Add(Path.Combine(parent, "Live for Speed"));
            }
            foreach (var drive in DriveInfo.GetDrives())
            {
                if (drive.DriveType != DriveType.Fixed)
                    continue;
                foreach (var relative in new[] { "LFS", "Live for Speed", @"Games\LFS", @"Games\Live for Speed" })
                    paths.Add(Path.Combine(drive.Name, relative));
            }
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var candidate in paths)
            {
                if (!HasGame(candidate))
                    continue;
                try
                {
                    var full = Path.GetFullPath(candidate);
                    if (!seen.Add(full))
                        continue;
                    if (DetectGameBuild(full) != null)
                        return full;
                }
                catch (IOException) { }
                catch (UnauthorizedAccessException) { }
            }
            return null;
        }

        private static void AddRegisteredFolders(List<string> paths, RegistryHive hive, RegistryView view)
        {
            try
            {
                using (var root = RegistryKey.OpenBaseKey(hive, view))
                using (var app = root.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\LFS.exe"))
                using (var uninstall = root.OpenSubKey(@"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall"))
                {
                    if (app != null)
                        AddExecutableFolder(paths, app.GetValue(null) as string);
                    if (uninstall == null)
                        return;
                    foreach (var name in uninstall.GetSubKeyNames())
                        using (var key = uninstall.OpenSubKey(name))
                        {
                            var displayName = key == null ? null : key.GetValue("DisplayName") as string;
                            if (displayName == null || !displayName.StartsWith("Live for Speed", StringComparison.OrdinalIgnoreCase))
                                continue;
                            paths.Add(key.GetValue("InstallLocation") as string);
                            AddExecutableFolder(paths, key.GetValue("DisplayIcon") as string);
                            AddExecutableFolder(paths, key.GetValue("UninstallString") as string);
                        }
                }
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
            catch (System.Security.SecurityException) { }
        }

        private static void AddExecutableFolder(List<string> paths, string command)
        {
            if (String.IsNullOrWhiteSpace(command))
                return;
            command = command.Trim();
            int end = command.IndexOf(".exe", StringComparison.OrdinalIgnoreCase);
            if (end < 0)
                return;
            try { paths.Add(Path.GetDirectoryName(command.Substring(0, end + 4).TrimStart('"'))); }
            catch (ArgumentException) { }
        }

        private void ChooseFolder()
        {
            string picked = ModernFolderPicker.PickFolder(
                this,
                Ui.T("LFS.exe dosyasının bulunduğu klasörü seç", "Choose the folder containing LFS.exe"),
                folderHost.Inner.Text.Trim());
            if (!String.IsNullOrWhiteSpace(picked))
                folderHost.Inner.Text = picked;
        }

        private void RefreshActions()
        {
            Text = Ui.T("LfsPad Kurulum Sihirbazı", "LfsPad Setup Wizard");
            langTr.ActiveToggle = !Ui.English;
            langEn.ActiveToggle = Ui.English;
            langTr.Enabled = page == Page.Welcome || page == Page.Folder;
            langEn.Enabled = page == Page.Welcome || page == Page.Folder;

            folderLabel.Text = Ui.T("Live for Speed kurulum klasörü", "Live for Speed installation folder");
            browse.Text = Ui.T("Göz at…", "Browse…");
            remove.Text = Ui.T("LfsPad’i Kaldır…", "Uninstall LfsPad…");
            diagnose.Text = Ui.T("Tanıla / Onar…", "Diagnose / Repair…");
            license.Text = Ui.T("Üçüncü taraf lisansları", "Third-party licenses");
            back.Text = Ui.T("← Geri", "← Back");
            cancel.Text = Ui.T("İptal", "Cancel");

            string root = folderHost.Inner.Text.Trim();
            bool valid = HasGame(root);
            bool installed = valid && HasInstallation(root);

            folderLabel.Visible = page == Page.Folder;
            folderHost.Visible = page == Page.Folder;
            browse.Visible = page == Page.Folder;
            remove.Visible = page == Page.Folder && installed;
            diagnose.Visible = page == Page.Folder && valid;
            diagnose.Location = new Point(installed ? 206 : 28, 274);
            progress.Visible = page == Page.Working;

            back.Visible = page == Page.Folder;
            next.Visible = page != Page.Working;
            cancel.Visible = page != Page.Finished;
            cancel.Enabled = page != Page.Working;
            next.Enabled = page != Page.Folder || (valid && verifiedHashChecked && verifiedBuildVersion != null);

            switch (page)
            {
                case Page.Welcome:
                    headerTitleText = Ui.T("LfsPad Kurulumuna Hoş Geldin", "Welcome to LfsPad Setup");
                    headerSubtitleText = Ui.T("Live for Speed menüleri, garaj, kısayollar ve titreşim için yerel gamepad desteği.",
                        "Native controller support for Live for Speed menus, garage, shortcuts, and rumble.");
                    next.Text = Ui.T("İleri →", "Next →");
                    break;
                case Page.Folder:
                    headerTitleText = Ui.T("Oyun Klasörünü Seç", "Select Game Folder");
                    headerSubtitleText = Ui.T("LFS.exe dosyasının bulunduğu Live for Speed klasörünü belirle.",
                        "Choose the Live for Speed directory containing LFS.exe.");
                    next.Text = installed ? Ui.T("Güncelle", "Update") : Ui.T("Kur", "Install");
                    break;
                case Page.Working:
                    headerTitleText = Ui.T("Kurulum Uygulanıyor", "Applying Changes");
                    headerSubtitleText = Ui.T("Dosyalar doğrulanıp oyun klasörüne yerleştiriliyor…",
                        "Verifying and copying files to your Live for Speed directory…");
                    break;
                case Page.Finished:
                    headerTitleText = Ui.T("İşlem Tamamlandı", "Setup Complete");
                    headerSubtitleText = Ui.T("Kurulum sihirbazından çıkabilirsin.", "You can now close the setup wizard.");
                    next.Text = Ui.T("Bitir", "Finish");
                    break;
            }

            if (page == Page.Folder)
            {
                back.Location = new Point(176, 14);
                next.Location = new Point(274, 14);
                cancel.Location = new Point(390, 14);
            }
            else if (page == Page.Finished)
            {
                next.Location = new Point(374, 14);
            }
            else
            {
                next.Location = new Point(274, 14);
                cancel.Location = new Point(390, 14);
            }

            sidebar.Invalidate();
            headerPanel.Invalidate();
            bodyPanel.Invalidate();
            footerPanel.Invalidate();
        }

        private void PaintSidebar(object sender, PaintEventArgs e)
        {
            var g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.ClearTypeGridFit;

            var fullRect = new Rectangle(0, 0, sidebar.Width, sidebar.Height);
            using (var bg = new LinearGradientBrush(fullRect, Color.FromArgb(11, 18, 28), Color.FromArgb(16, 30, 48), LinearGradientMode.Vertical))
                g.FillRectangle(bg, fullRect);

            // Subtle diagonal motorsport accents matching README banner
            using (var b1 = new SolidBrush(Color.FromArgb(16, 218, 255, 87)))
            using (var b2 = new SolidBrush(Color.FromArgb(18, 65, 255, 196)))
            using (var b3 = new SolidBrush(Color.FromArgb(16, 210, 98, 32)))
            {
                g.FillPolygon(b1, new PointF[] { new PointF(140, 0), new PointF(172, 0), new PointF(90, 476), new PointF(58, 476) });
                g.FillPolygon(b2, new PointF[] { new PointF(180, 0), new PointF(206, 0), new PointF(124, 476), new PointF(98, 476) });
                g.FillPolygon(b3, new PointF[] { new PointF(212, 0), new PointF(226, 0), new PointF(150, 476), new PointF(132, 476) });
            }

            // Right hairline divider
            using (var div = new Pen(Color.FromArgb(36, 56, 78)))
                g.DrawLine(div, sidebar.Width - 1, 0, sidebar.Width - 1, sidebar.Height);

            // Brand header
            DrawUtil.DrawLfsPadEmblem(g, 20f, 22f, 50f);
            using (var titleFont = new Font("Segoe UI", 16.5f, FontStyle.Bold))
            using (var pillFont = new Font("Segoe UI", 8.25f, FontStyle.Bold))
            using (var subFont = new Font("Segoe UI", 8.25f))
            {
                TextRenderer.DrawText(g, "LfsPad", titleFont, new Point(78, 20), Color.White, TextFormatFlags.NoPadding);

                string ver = "v" + Ui.VersionText;
                var verSz = TextRenderer.MeasureText(ver, pillFont, new Size(200, 30), TextFormatFlags.NoPadding);
                var pillRect = new RectangleF(80f, 51f, Math.Max(46, verSz.Width + 14), 20f);
                using (var pPath = DrawUtil.RoundedRect(pillRect, 5f))
                using (var pFill = new SolidBrush(Color.FromArgb(23, 45, 62)))
                using (var pPen = new Pen(Color.FromArgb(65, 255, 196), 1.1f))
                {
                    g.FillPath(pFill, pPath);
                    g.DrawPath(pPen, pPath);
                }
                TextRenderer.DrawText(g, ver, pillFont, Rectangle.Round(pillRect), Color.FromArgb(65, 255, 196),
                    TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding);

                TextRenderer.DrawText(g, "LFS " + SupportedBuilds.Summary, subFont, new Point(20, 86),
                    Color.FromArgb(148, 174, 200), TextFormatFlags.NoPadding);
            }

            // Horizontal divider
            using (var hDiv = new Pen(Color.FromArgb(35, 55, 78)))
                g.DrawLine(hDiv, 20, 114, sidebar.Width - 20, 114);

            // 4-Step Wizard Tracker
            string[] steps = new string[]
            {
                Ui.T("Hoş Geldin", "Welcome"),
                Ui.T("Oyun Klasörü", "Game Folder"),
                Ui.T("Kurulum", "Installing"),
                Ui.T("Tamamlandı", "Complete")
            };
            int activeIdx = (int)page;
            using (var numFont = new Font("Segoe UI", 8.5f, FontStyle.Bold))
            using (var stepFont = new Font("Segoe UI", 9.5f, FontStyle.Regular))
            using (var activeFont = new Font("Segoe UI", 9.5f, FontStyle.Bold))
            {
                for (int i = 0; i < steps.Length; i++)
                {
                    int y = 136 + i * 52;
                    bool done = i < activeIdx || (page == Page.Finished && i == 3);
                    bool active = i == activeIdx && page != Page.Finished;

                    if (active)
                    {
                        var rowRect = new RectangleF(14f, y - 8f, sidebar.Width - 28f, 38f);
                        using (var rPath = DrawUtil.RoundedRect(rowRect, 8f))
                        using (var rBrush = new SolidBrush(Color.FromArgb(34, 65, 255, 196)))
                        using (var rPen = new Pen(Color.FromArgb(90, 65, 255, 196), 1f))
                        {
                            g.FillPath(rBrush, rPath);
                            g.DrawPath(rPen, rPath);
                        }
                    }

                    // Connector line to next circle
                    if (i < steps.Length - 1)
                    {
                        Color lineCol = done ? Color.FromArgb(65, 255, 196) : Color.FromArgb(46, 68, 92);
                        using (var lPen = new Pen(lineCol, 1.6f))
                            g.DrawLine(lPen, 32f, y + 23f, 32f, y + 41f);
                    }

                    var cRect = new RectangleF(21f, y, 22f, 22f);
                    if (done)
                    {
                        using (var fill = new SolidBrush(Color.FromArgb(65, 255, 196)))
                            g.FillEllipse(fill, cRect);
                        using (var chk = new Pen(Color.FromArgb(11, 18, 28), 2.1f))
                        {
                            chk.StartCap = LineCap.Round;
                            chk.EndCap = LineCap.Round;
                            g.DrawLines(chk, new PointF[] { new PointF(26.5f, y + 11.2f), new PointF(30.2f, y + 14.8f), new PointF(37.5f, y + 7.4f) });
                        }
                        TextRenderer.DrawText(g, steps[i], stepFont, new Point(54, y + 2), Color.FromArgb(215, 232, 245), TextFormatFlags.NoPadding);
                    }
                    else if (active)
                    {
                        using (var ring = new Pen(Color.FromArgb(65, 255, 196), 2.0f))
                        using (var dot = new SolidBrush(Color.FromArgb(65, 255, 196)))
                        {
                            g.DrawEllipse(ring, cRect);
                            g.FillEllipse(dot, 28f, y + 7f, 8f, 8f);
                        }
                        TextRenderer.DrawText(g, steps[i], activeFont, new Point(54, y + 2), Color.White, TextFormatFlags.NoPadding);
                    }
                    else
                    {
                        using (var ring = new Pen(Color.FromArgb(64, 90, 118), 1.4f))
                            g.DrawEllipse(ring, cRect);
                        TextRenderer.DrawText(g, (i + 1).ToString(), numFont, Rectangle.Round(cRect), Color.FromArgb(132, 154, 178),
                            TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding);
                        TextRenderer.DrawText(g, steps[i], stepFont, new Point(54, y + 2), Color.FromArgb(136, 158, 182), TextFormatFlags.NoPadding);
                    }
                }
            }

            // Bottom language label & license caption
            using (var metaFont = new Font("Segoe UI", 8f))
            {
                TextRenderer.DrawText(g, Ui.T("Dil / Language", "Language / Dil"), metaFont, new Point(20, 393),
                    Color.FromArgb(130, 154, 178), TextFormatFlags.NoPadding);
                TextRenderer.DrawText(g, Ui.T("RFS Uyumlu · MIT Lisansı", "RFS Compatible · MIT License"), metaFont, new Point(20, 449),
                    Color.FromArgb(108, 132, 156), TextFormatFlags.NoPadding);
            }
        }

        private void PaintHeader(object sender, PaintEventArgs e)
        {
            var g = e.Graphics;
            g.TextRenderingHint = TextRenderingHint.ClearTypeGridFit;
            using (var titleFont = new Font("Segoe UI", 14.5f, FontStyle.Bold))
            using (var subFont = new Font("Segoe UI", 9.25f))
            {
                TextRenderer.DrawText(g, headerTitleText, titleFont, new Point(28, 16), Color.FromArgb(15, 23, 42), TextFormatFlags.NoPadding);
                TextRenderer.DrawText(g, headerSubtitleText, subFont, new Rectangle(28, 46, headerPanel.Width - 48, 28),
                    Color.FromArgb(82, 96, 113), TextFormatFlags.NoPadding | TextFormatFlags.EndEllipsis);
            }
            using (var pen = new Pen(Color.FromArgb(230, 236, 242)))
                g.DrawLine(pen, 0, headerPanel.Height - 1, headerPanel.Width, headerPanel.Height - 1);
        }

        private void PaintFooter(object sender, PaintEventArgs e)
        {
            using (var pen = new Pen(Color.FromArgb(226, 232, 240)))
                e.Graphics.DrawLine(pen, 0, 0, footerPanel.Width, 0);
        }

        private void PaintCard(Graphics g, RectangleF rect, Color fill, Color border, Color? leftAccent, string title, string detail, Color titleColor, Color detailColor)
        {
            using (var path = DrawUtil.RoundedRect(rect, 8f))
            using (var bg = new SolidBrush(fill))
            using (var pen = new Pen(border, 1f))
            {
                g.FillPath(bg, path);
                g.DrawPath(pen, path);
                if (leftAccent.HasValue)
                {
                    g.SetClip(path);
                    using (var ab = new SolidBrush(leftAccent.Value))
                        g.FillRectangle(ab, rect.X, rect.Y, 4.5f, rect.Height);
                    g.ResetClip();
                }
            }
            int tx = (int)rect.X + (leftAccent.HasValue ? 18 : 14);
            int tw = (int)rect.Width - (leftAccent.HasValue ? 28 : 24);
            using (var tf = new Font("Segoe UI", 9.5f, FontStyle.Bold))
            using (var df = new Font("Segoe UI", 8.75f))
            {
                TextRenderer.DrawText(g, title, tf, new Rectangle(tx, (int)rect.Y + 10, tw, 20), titleColor,
                    TextFormatFlags.NoPadding | TextFormatFlags.EndEllipsis);
                TextRenderer.DrawText(g, detail, df, new Rectangle(tx, (int)rect.Y + 32, tw, (int)rect.Height - 38), detailColor,
                    TextFormatFlags.NoPadding | TextFormatFlags.WordBreak);
            }
        }

        private void PaintBody(object sender, PaintEventArgs e)
        {
            var g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.ClearTypeGridFit;
            int w = bodyPanel.Width - 56;

            if (page == Page.Welcome)
            {
                PaintCard(g, new RectangleF(28, 22, w, 68),
                    Color.FromArgb(248, 250, 252), Color.FromArgb(226, 232, 240), Color.FromArgb(15, 118, 110),
                    Ui.T("Menüler, garaj ve RFS imleci", "Menus, garage & RFS pointer"),
                    Ui.T("XInput, PlayStation ve SDL3 kollarla menülerde gezin; Türkçe Q ekran klavyesiyle yaz.",
                         "Navigate every LFS screen with XInput, PlayStation, or SDL3 gamepads and type with the on-screen keyboard."),
                    Color.FromArgb(15, 23, 42), Color.FromArgb(71, 85, 105));

                PaintCard(g, new RectangleF(28, 102, w, 68),
                    Color.FromArgb(248, 250, 252), Color.FromArgb(226, 232, 240), Color.FromArgb(210, 98, 32),
                    Ui.T("38 sürüş kısayolu ve titreşim", "38 driving shortcuts & rumble"),
                    Ui.T("D-pad sinyalleri, farlar, hızlı işlem merkezi, direksiyon yardımı ve telemetri titreşimi.",
                         "On-track signals, lights, 4-tab Quick Menu hub, steering assist, and telemetry rumble."),
                    Color.FromArgb(15, 23, 42), Color.FromArgb(71, 85, 105));

                PaintCard(g, new RectangleF(28, 182, w, 68),
                    Color.FromArgb(248, 250, 252), Color.FromArgb(226, 232, 240), Color.FromArgb(37, 99, 235),
                    Ui.T("Güvenli yedekleme ve tek tıkla kaldırma", "Safe backup & one-click uninstall"),
                    Ui.T("Var olan dosyalar yedeklenir, RFS moduna dokunulmaz ve istediğin zaman temizce kaldırılır.",
                         "Backs up existing files automatically, keeps RFS intact, and removes cleanly at any time."),
                    Color.FromArgb(15, 23, 42), Color.FromArgb(71, 85, 105));

                var tipRect = new RectangleF(28, 266, w, 40);
                using (var path = DrawUtil.RoundedRect(tipRect, 7f))
                using (var fill = new SolidBrush(Color.FromArgb(240, 253, 250)))
                using (var pen = new Pen(Color.FromArgb(153, 246, 228)))
                {
                    g.FillPath(fill, path);
                    g.DrawPath(pen, path);
                }
                using (var tipFont = new Font("Segoe UI", 8.75f, FontStyle.Bold))
                {
                    TextRenderer.DrawText(g,
                        Ui.T("Devam etmeden önce Live for Speed açıksa kapatın.", "Close Live for Speed before continuing if it is running."),
                        tipFont, Rectangle.Round(tipRect), Color.FromArgb(17, 94, 89),
                        TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.NoPadding);
                }
            }
            else if (page == Page.Folder)
            {
                string root = folderHost.Inner.Text.Trim();
                bool valid = HasGame(root);
                bool installed = valid && HasInstallation(root);

                Color cardBg, cardBorder, titleCol, detailCol;
                string badgeTitle, badgeDetail;

                if (valid)
                {
                    if (!verifiedHashChecked)
                    {
                        cardBg = Color.FromArgb(248, 250, 252);
                        cardBorder = Color.FromArgb(203, 213, 225);
                        titleCol = Color.FromArgb(30, 41, 59);
                        detailCol = Color.FromArgb(71, 85, 105);
                        badgeTitle = Ui.T("LFS.exe sürümü doğrulanıyor…", "Verifying LFS.exe build…");
                        badgeDetail = Ui.T("Seçili klasördeki oyun dosyası kontrol ediliyor.", "Checking executable signature in the selected folder.");
                    }
                    else if (verifiedBuildVersion != null)
                    {
                        cardBg = Color.FromArgb(236, 253, 245);
                        cardBorder = Color.FromArgb(167, 243, 208);
                        titleCol = Color.FromArgb(6, 95, 70);
                        detailCol = Color.FromArgb(4, 120, 87);
                        badgeTitle = Ui.T("Doğrulandı: Live for Speed " + verifiedBuildVersion, "Verified: Live for Speed " + verifiedBuildVersion);
                        badgeDetail = installed
                            ? Ui.T("Bu klasörde mevcut bir LfsPad kurulumu bulundu — güncellemeye hazır.", "Existing LfsPad installation detected — ready to update.")
                            : (String.Equals(root, detectedFolder, StringComparison.OrdinalIgnoreCase)
                                ? Ui.T("Oyun klasörü otomatik bulundu. Kuruluma hazır.", "Game folder detected automatically. Ready to install.")
                                : Ui.T("Seçilen klasör kuruluma hazır.", "Selected folder is ready to install."));
                    }
                    else
                    {
                        cardBg = Color.FromArgb(255, 251, 235);
                        cardBorder = Color.FromArgb(253, 230, 138);
                        titleCol = Color.FromArgb(146, 64, 14);
                        detailCol = Color.FromArgb(180, 83, 9);
                        badgeTitle = Ui.T("LFS.exe bulundu (doğrulanmamış sürüm)", "LFS.exe found (unverified build)");
                        badgeDetail = Ui.T("Kurulum betiği yalnızca doğrulanmış " + SupportedBuilds.Summary + " sürümlerini kurar.",
                            "Setup only installs onto verified LFS " + SupportedBuilds.Summary + " builds.");
                    }
                }
                else
                {
                    cardBg = Color.FromArgb(248, 250, 252);
                    cardBorder = Color.FromArgb(226, 232, 240);
                    titleCol = Color.FromArgb(51, 65, 85);
                    detailCol = Color.FromArgb(100, 116, 139);
                    badgeTitle = searching
                        ? Ui.T("Live for Speed aranıyor…", "Searching for Live for Speed…")
                        : Ui.T("Klasör seçilmedi", "No folder selected");
                    badgeDetail = Ui.T("Örnek: C:\\LFS — LFS.exe dosyasının bulunduğu klasörü seç.",
                        "Example: C:\\LFS — select the folder containing LFS.exe.");
                }

                PaintCard(g, new RectangleF(28, 92, w, 72), cardBg, cardBorder, null,
                    badgeTitle, badgeDetail, titleCol, detailCol);

                PaintCard(g, new RectangleF(28, 178, w, 78),
                    Color.FromArgb(248, 250, 252), Color.FromArgb(226, 232, 240), null,
                    Ui.T("Kurulacak bileşenler", "Components to install"),
                    Ui.T("• dxgi.dll (oyunla otomatik yüklenen LfsPad modülü)\r\n• LfsPad.ini ve data\\script\\autoexec.lfs (/insim UDP yedeği)",
                         "• dxgi.dll (loads LfsPad automatically with LFS)\r\n• LfsPad.ini & data\\script\\autoexec.lfs (/insim UDP setup)"),
                    Color.FromArgb(30, 41, 59), Color.FromArgb(71, 85, 105));
            }
            else if (page == Page.Working)
            {
                using (var titleFont = new Font("Segoe UI", 12f, FontStyle.Bold))
                using (var bodyFont = new Font("Segoe UI", 9.25f))
                {
                    TextRenderer.DrawText(g, workingHeadline, titleFont, new Point(28, 88),
                        Color.FromArgb(15, 23, 42), TextFormatFlags.NoPadding);
                    TextRenderer.DrawText(g, Ui.T("Hedef klasör: ", "Target folder: ") + folderHost.Inner.Text.Trim(), bodyFont,
                        new Rectangle(28, 158, w, 24), Color.FromArgb(82, 96, 113), TextFormatFlags.NoPadding | TextFormatFlags.EndEllipsis);
                    TextRenderer.DrawText(g, Ui.T("Lütfen sihirbaz tamamlanana kadar bekleyin…", "Please wait until Setup finishes applying changes…"),
                        bodyFont, new Point(28, 190), Color.FromArgb(100, 116, 139), TextFormatFlags.NoPadding);
                }
            }
            else if (page == Page.Finished)
            {
                float cx = 28f;
                float cy = 40f;
                using (var badgeBg = new SolidBrush(Color.FromArgb(220, 252, 231)))
                using (var badgeRing = new Pen(Color.FromArgb(34, 197, 94), 2f))
                using (var chkPen = new Pen(Color.FromArgb(21, 128, 61), 3f))
                {
                    g.FillEllipse(badgeBg, cx, cy, 52f, 52f);
                    g.DrawEllipse(badgeRing, cx, cy, 52f, 52f);
                    chkPen.StartCap = LineCap.Round;
                    chkPen.EndCap = LineCap.Round;
                    g.DrawLines(chkPen, new PointF[] { new PointF(cx + 15f, cy + 27f), new PointF(cx + 23f, cy + 35f), new PointF(cx + 38f, cy + 19f) });
                }

                string doneHeading = lastActionUninstall
                    ? Ui.T("LfsPad Kaldırıldı", "LfsPad Uninstalled")
                    : (lastActionUpdate ? Ui.T("LfsPad Güncellendi", "LfsPad Updated") : Ui.T("LfsPad Kuruldu", "LfsPad Installed"));
                using (var hFont = new Font("Segoe UI", 14f, FontStyle.Bold))
                using (var sFont = new Font("Segoe UI", 9.5f))
                {
                    TextRenderer.DrawText(g, doneHeading, hFont, new Point(94, 42), Color.FromArgb(15, 23, 42), TextFormatFlags.NoPadding);
                    TextRenderer.DrawText(g, finishedMessage, sFont, new Rectangle(94, 72, w - 66, 26), Color.FromArgb(71, 85, 105),
                        TextFormatFlags.NoPadding | TextFormatFlags.EndEllipsis);
                }

                PaintCard(g, new RectangleF(28, 124, w, 72),
                    Color.FromArgb(248, 250, 252), Color.FromArgb(226, 232, 240), Color.FromArgb(15, 118, 110),
                    Ui.T("Nasıl kullanılır?", "How to open LfsPad settings"),
                    lastActionUninstall
                        ? Ui.T("Oyun klasöründeki yedek dosyalar geri yüklendi. İstediğin zaman bu kurulumla yeniden kurabilirsin.",
                               "Your original files were restored. You can reinstall LfsPad anytime with this setup.")
                        : Ui.T("Live for Speed açıldığında Seçenekler → LfsPad sayfasına gir veya menüde LT + RT tuşlarını 350 ms basılı tut.",
                               "Start Live for Speed and open Options → LfsPad, or hold LT + RT for 350 ms in menus."),
                    Color.FromArgb(15, 23, 42), Color.FromArgb(71, 85, 105));

                PaintCard(g, new RectangleF(28, 210, w, 58),
                    Color.FromArgb(248, 250, 252), Color.FromArgb(226, 232, 240), null,
                    Ui.T("Kurulum klasörü", "Installation folder"),
                    folderHost.Inner.Text.Trim(),
                    Color.FromArgb(30, 41, 59), Color.FromArgb(82, 96, 113));
            }
        }

        private async Task Apply(bool uninstall)
        {
            if (page != Page.Folder)
                return;
            try
            {
                string root = Path.GetFullPath(folderHost.Inner.Text.Trim());
                if (!HasGame(root))
                    throw new InvalidOperationException(Ui.T("Seçilen klasörde LFS.exe bulunamadı.", "LFS.exe was not found in the selected folder."));
                if (!uninstall && (!verifiedHashChecked || verifiedBuildVersion == null))
                    throw new InvalidOperationException(Ui.T(
                        "Kurulum yalnızca doğrulanmış " + SupportedBuilds.Summary + " sürümlerini kurar.",
                        "Setup only installs onto verified LFS " + SupportedBuilds.Summary + " builds."));
                if (uninstall && MessageBox.Show(this, Ui.T("Bu klasördeki LfsPad kaldırılsın mı?", "Uninstall LfsPad from this folder?"),
                    "LfsPad", MessageBoxButtons.YesNo, MessageBoxIcon.Question,
                    MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                    return;

                bool isUpdate = !uninstall && HasInstallation(root);
                lastActionUninstall = uninstall;
                lastActionUpdate = isUpdate;
                workingHeadline = uninstall
                    ? Ui.T("LfsPad kaldırılıyor…", "Uninstalling LfsPad…")
                    : (isUpdate ? Ui.T("LfsPad güncelleniyor…", "Updating LfsPad…") : Ui.T("LfsPad kuruluyor…", "Installing LfsPad…"));

                page = Page.Working;
                RefreshActions();
                UseWaitCursor = true;
                string result = await Task.Run(() => RunOperation(root, uninstall));
                finishedMessage = result;
                page = Page.Finished;
                RefreshActions();
                next.Focus();
            }
            catch (Exception exception)
            {
                page = Page.Folder;
                RefreshActions();
                MessageBox.Show(this, exception.Message, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }
            finally
            {
                UseWaitCursor = false;
            }
        }

        private static Stream GetResource(string name)
        {
            var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
            if (stream == null)
                throw new InvalidOperationException(Ui.T("Kurulum dosyası eksik. EXE’yi yeniden indir.", "The setup file is incomplete. Download it again."));
            return stream;
        }

        private void ShowLicenses()
        {
            var text = new StringBuilder();
            foreach (var file in new[] { "Dear-ImGui-LICENSE.txt", "SDL-LICENSE.txt", "SDL-HIDAPI-LICENSE.txt" })
            {
                using (var reader = new StreamReader(GetResource(file)))
                    text.AppendLine("=== " + file + " ===").AppendLine().AppendLine(reader.ReadToEnd()).AppendLine();
            }
            using (var dialogFont = new Font("Segoe UI", 9f))
            using (var boxFont = new Font("Consolas", 8.75f))
            using (var dialog = new Form
            {
                Text = Ui.T("Üçüncü taraf lisansları", "Third-party licenses"),
                StartPosition = FormStartPosition.CenterParent,
                ClientSize = new Size(620, 460),
                BackColor = Color.White,
                MinimizeBox = false,
                Font = dialogFont,
                Icon = this.Icon
            })
            {
                var box = new TextBox
                {
                    Text = text.ToString(),
                    ReadOnly = true,
                    Multiline = true,
                    ScrollBars = ScrollBars.Vertical,
                    Dock = DockStyle.Fill,
                    BackColor = Color.White,
                    Font = boxFont,
                    BorderStyle = BorderStyle.FixedSingle
                };
                var bottom = new Panel { Dock = DockStyle.Bottom, Height = 52, BackColor = Color.FromArgb(248, 250, 252) };
                var close = new WizardButton { Kind = WizardButtonKind.Primary, Text = Ui.T("Kapat", "Close"), Size = new Size(92, 32), Location = new Point(514, 10) };
                close.Click += delegate { dialog.Close(); };
                bottom.Controls.Add(close);
                dialog.CancelButton = close;
                dialog.Controls.Add(box);
                dialog.Controls.Add(bottom);
                dialog.ShowDialog(this);
            }
        }

        private static byte[] GetResourceBytes(string name)
        {
            using (Stream source = GetResource(name))
            using (var ms = new MemoryStream())
            {
                source.CopyTo(ms);
                return ms.ToArray();
            }
        }

        private static PayloadProvider CreateEmbeddedPayload()
        {
            return new PayloadProvider(delegate(string name)
            {
                Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(name);
                if (stream == null)
                    return null;
                using (stream)
                using (var ms = new MemoryStream())
                {
                    stream.CopyTo(ms);
                    return ms.ToArray();
                }
            });
        }

        private void ShowDiagnostics()
        {
            string root = folderHost.Inner.Text.Trim();
            if (!HasGame(root))
                return;
            byte[] dllBytes = GetResourceBytes("dxgi.dll");
            DiagnosticReport report = LfsPadInstaller.Diagnose(root, dllBytes, Ui.English);

            using (var dialogFont = new Font("Segoe UI", 9f))
            using (var boxFont = new Font("Consolas", 8.75f))
            using (var dialog = new Form
            {
                Text = Ui.T("LfsPad Tanılama ve Onarım", "LfsPad Diagnostics & Repair"),
                StartPosition = FormStartPosition.CenterParent,
                ClientSize = new Size(760, 460),
                BackColor = Color.White,
                MinimizeBox = false,
                Font = dialogFont,
                Icon = this.Icon
            })
            {
                var box = new TextBox
                {
                    Text = report.FormatSummary(Ui.English),
                    ReadOnly = true,
                    Multiline = true,
                    ScrollBars = ScrollBars.Vertical,
                    Dock = DockStyle.Fill,
                    BackColor = Color.White,
                    Font = boxFont,
                    BorderStyle = BorderStyle.FixedSingle
                };
                var bottom = new Panel { Dock = DockStyle.Bottom, Height = 52, BackColor = Color.FromArgb(248, 250, 252) };
                var repairBtn = new WizardButton
                {
                    Kind = WizardButtonKind.Primary,
                    Text = Ui.T("Kurulumu Onar", "Repair Installation"),
                    Size = new Size(138, 32),
                    Location = new Point(14, 10),
                    Enabled = report.CanRepair
                };
                var backupBtn = new WizardButton
                {
                    Kind = WizardButtonKind.Secondary,
                    Text = Ui.T("Ayarları Yedekle", "Backup Config"),
                    Size = new Size(124, 32),
                    Location = new Point(160, 10),
                    Enabled = File.Exists(Path.Combine(root, "LfsPad.ini"))
                };
                var restoreBtn = new WizardButton
                {
                    Kind = WizardButtonKind.Secondary,
                    Text = Ui.T("Yedekten Yükle", "Restore Config"),
                    Size = new Size(124, 32),
                    Location = new Point(292, 10)
                };
                var logBtn = new WizardButton
                {
                    Kind = WizardButtonKind.Secondary,
                    Text = File.Exists(report.LogPath) ? Ui.T("Günlüğü Aç", "Open Log") : Ui.T("Klasörü Aç", "Open Folder"),
                    Size = new Size(112, 32),
                    Location = new Point(424, 10)
                };
                var close = new WizardButton
                {
                    Kind = WizardButtonKind.Secondary,
                    Text = Ui.T("Kapat", "Close"),
                    Size = new Size(92, 32),
                    Location = new Point(654, 10)
                };
                repairBtn.Click += delegate
                {
                    try
                    {
                        InstallResult res = LfsPadInstaller.InstallOrUpdate(root, CreateEmbeddedPayload(), Ui.English, true);
                        report = LfsPadInstaller.Diagnose(root, dllBytes, Ui.English);
                        box.Text = report.FormatSummary(Ui.English);
                        repairBtn.Enabled = report.CanRepair;
                        backupBtn.Enabled = File.Exists(Path.Combine(root, "LfsPad.ini"));
                        logBtn.Text = File.Exists(report.LogPath) ? Ui.T("Günlüğü Aç", "Open Log") : Ui.T("Klasörü Aç", "Open Folder");
                        RefreshActions();
                        MessageBox.Show(dialog, res.Message, dialog.Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
                    }
                    catch (Exception ex)
                    {
                        MessageBox.Show(dialog, ex.Message, dialog.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    }
                };
                backupBtn.Click += delegate
                {
                    using (var sfd = new SaveFileDialog
                    {
                        Title = Ui.T("LfsPad Ayarlarını Yedekle", "Back Up LfsPad Configuration"),
                        Filter = "LfsPad INI (*.ini)|*.ini",
                        FileName = "LfsPad-backup.ini",
                        InitialDirectory = root
                    })
                    {
                        if (sfd.ShowDialog(dialog) == DialogResult.OK)
                        {
                            try
                            {
                                string msg = LfsPadInstaller.ExportConfig(root, sfd.FileName, Ui.English);
                                MessageBox.Show(dialog, msg, dialog.Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
                            }
                            catch (Exception ex)
                            {
                                MessageBox.Show(dialog, ex.Message, dialog.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                            }
                        }
                    }
                };
                restoreBtn.Click += delegate
                {
                    using (var ofd = new OpenFileDialog
                    {
                        Title = Ui.T("LfsPad Ayar Yedeğini Seç", "Select LfsPad Configuration Backup"),
                        Filter = "LfsPad INI (*.ini)|*.ini|All files (*.*)|*.*",
                        InitialDirectory = root
                    })
                    {
                        if (ofd.ShowDialog(dialog) == DialogResult.OK)
                        {
                            try
                            {
                                string msg = LfsPadInstaller.ImportConfig(root, ofd.FileName, Ui.English);
                                report = LfsPadInstaller.Diagnose(root, dllBytes, Ui.English);
                                box.Text = report.FormatSummary(Ui.English);
                                backupBtn.Enabled = File.Exists(Path.Combine(root, "LfsPad.ini"));
                                MessageBox.Show(dialog, msg, dialog.Text, MessageBoxButtons.OK, MessageBoxIcon.Information);
                            }
                            catch (Exception ex)
                            {
                                MessageBox.Show(dialog, ex.Message, dialog.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                            }
                        }
                    }
                };
                logBtn.Click += delegate
                {
                    try
                    {
                        if (File.Exists(report.LogPath))
                            Process.Start("explorer.exe", "/select,\"" + report.LogPath + "\"");
                        else if (Directory.Exists(report.GameDirectory))
                            Process.Start("explorer.exe", "\"" + report.GameDirectory + "\"");
                    }
                    catch { }
                };
                close.Click += delegate { dialog.Close(); };
                bottom.Controls.Add(repairBtn);
                bottom.Controls.Add(backupBtn);
                bottom.Controls.Add(restoreBtn);
                bottom.Controls.Add(logBtn);
                bottom.Controls.Add(close);
                dialog.CancelButton = close;
                dialog.Controls.Add(box);
                dialog.Controls.Add(bottom);
                dialog.ShowDialog(this);
            }
        }

        private static string RunOperation(string root, bool uninstall)
        {
            if (root.IndexOfAny(Path.GetInvalidPathChars()) >= 0 || root.Contains("\""))
                throw new InvalidOperationException(Ui.T("Oyun klasörünün yolu geçersiz.", "The game folder path is invalid."));
            if (uninstall)
                return LfsPadInstaller.Uninstall(root, Ui.English).Message;
            return LfsPadInstaller.InstallOrUpdate(root, CreateEmbeddedPayload(), Ui.English, false).Message;
        }
    }
}
