using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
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
                if (hr == unchecked((int)0x800704C7)) // ERROR_CANCELLED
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
        private enum ViewState { Ready, Working, Finished }

        private readonly Panel headerPanel = new Panel();
        private readonly Panel bodyPanel = new Panel();
        private readonly Panel footerPanel = new Panel();

        private readonly PictureBox headerIconBox = new PictureBox();
        private readonly Label headerTitleLabel = new Label();
        private readonly Label headerSubLabel = new Label();
        private readonly ComboBox langCombo = new ComboBox();

        private readonly Label folderLabel = new Label();
        private readonly TextBox folderBox = new TextBox();
        private readonly Button browseBtn = new Button();
        private readonly Label statusLabel = new Label();
        private readonly Label runningLabel = new Label();
        private readonly Label summaryHeading = new Label();
        private readonly Label summaryBody = new Label();

        private readonly Label workingLabel = new Label();
        private readonly ProgressBar workingProgress = new ProgressBar();
        private readonly Label workingPathLabel = new Label();

        private readonly Label doneTitleLabel = new Label();
        private readonly Label doneMessageLabel = new Label();
        private readonly Label doneHintLabel = new Label();
        private readonly CheckBox launchCheck = new CheckBox();

        private readonly LinkLabel diagnoseLink = new LinkLabel();
        private readonly LinkLabel uninstallLink = new LinkLabel();
        private readonly LinkLabel licenseLink = new LinkLabel();
        private readonly Button primaryBtn = new Button();
        private readonly Button closeBtn = new Button();

        private readonly System.Windows.Forms.Timer processPollTimer = new System.Windows.Forms.Timer();
        private readonly List<IDisposable> ownedResources = new List<IDisposable>();

        private ViewState view = ViewState.Ready;
        private bool searching = true;
        private bool lastActionUninstall;
        private bool lastActionUpdate;
        private bool gameRunning;
        private bool syncLangCombo;
        private string detectedFolder;
        private string verifiedBuildVersion;
        private bool verifiedHashChecked;
        private int probeSequence;
        private bool autoFocusReady;
        private string finishedMessage = "";
        private string workingHeadline = "";

        internal SetupWindow()
        {
            Font baseFont = SystemFonts.MessageBoxFont;
            var titleFont = new Font(baseFont.FontFamily, baseFont.Size + 2.5f, FontStyle.Bold);
            var boldFont = new Font(baseFont.FontFamily, baseFont.Size, FontStyle.Bold);
            var doneFont = new Font(baseFont.FontFamily, baseFont.Size + 1.5f, FontStyle.Bold);
            ownedResources.Add(titleFont);
            ownedResources.Add(boldFont);
            ownedResources.Add(doneFont);

            Font = baseFont;
            AutoScaleMode = AutoScaleMode.Font;
            ClientSize = new Size(520, 326);
            BackColor = SystemColors.Control;
            FormBorderStyle = FormBorderStyle.FixedDialog;
            MaximizeBox = false;

            try
            {
                string exePath = Assembly.GetExecutingAssembly().Location;
                if (String.IsNullOrEmpty(exePath))
                    exePath = Application.ExecutablePath;
                Icon exeIcon = Icon.ExtractAssociatedIcon(exePath);
                if (exeIcon != null)
                {
                    Icon = exeIcon;
                    try
                    {
                        using (var small = new Icon(exeIcon, 32, 32))
                        {
                            Bitmap bmp = small.ToBitmap();
                            ownedResources.Add(bmp);
                            headerIconBox.Image = bmp;
                        }
                    }
                    catch { }
                }
            }
            catch { }

            // Header bar
            headerPanel.Dock = DockStyle.Top;
            headerPanel.Height = 62;
            headerPanel.BackColor = SystemColors.Window;
            headerPanel.Paint += delegate(object sender, PaintEventArgs e)
            {
                using (var pen = new Pen(Color.FromArgb(217, 217, 217)))
                    e.Graphics.DrawLine(pen, 0, headerPanel.Height - 1, headerPanel.Width, headerPanel.Height - 1);
            };
            Controls.Add(headerPanel);

            headerIconBox.Bounds = new Rectangle(16, 15, 32, 32);
            headerIconBox.SizeMode = PictureBoxSizeMode.CenterImage;
            headerPanel.Controls.Add(headerIconBox);

            headerTitleLabel.Font = titleFont;
            headerTitleLabel.ForeColor = SystemColors.ControlText;
            headerTitleLabel.AutoSize = true;
            headerTitleLabel.Location = new Point(58, 12);
            headerPanel.Controls.Add(headerTitleLabel);

            headerSubLabel.ForeColor = SystemColors.GrayText;
            headerSubLabel.AutoSize = false;
            headerSubLabel.Bounds = new Rectangle(58, 36, 378, 18);
            headerSubLabel.AutoEllipsis = true;
            headerPanel.Controls.Add(headerSubLabel);

            langCombo.DropDownStyle = ComboBoxStyle.DropDownList;
            langCombo.Items.AddRange(new object[] { "TR", "EN" });
            langCombo.Bounds = new Rectangle(444, 19, 60, 23);
            langCombo.TabStop = false;
            syncLangCombo = true;
            langCombo.SelectedIndex = Ui.English ? 1 : 0;
            syncLangCombo = false;
            langCombo.SelectedIndexChanged += delegate
            {
                if (syncLangCombo)
                    return;
                SetLanguage(langCombo.SelectedIndex == 1);
            };
            headerPanel.Controls.Add(langCombo);

            // Footer action bar
            footerPanel.Dock = DockStyle.Bottom;
            footerPanel.Height = 48;
            footerPanel.BackColor = SystemColors.Control;
            footerPanel.Paint += delegate(object sender, PaintEventArgs e)
            {
                using (var pen = new Pen(Color.FromArgb(217, 217, 217)))
                    e.Graphics.DrawLine(pen, 0, 0, footerPanel.Width, 0);
            };
            Controls.Add(footerPanel);

            ConfigureLink(diagnoseLink);
            ConfigureLink(uninstallLink);
            ConfigureLink(licenseLink);
            footerPanel.Controls.Add(diagnoseLink);
            footerPanel.Controls.Add(uninstallLink);
            footerPanel.Controls.Add(licenseLink);

            primaryBtn.Size = new Size(96, 26);
            primaryBtn.UseVisualStyleBackColor = true;
            footerPanel.Controls.Add(primaryBtn);

            closeBtn.Size = new Size(88, 26);
            closeBtn.Location = new Point(416, 11);
            closeBtn.UseVisualStyleBackColor = true;
            footerPanel.Controls.Add(closeBtn);

            // Body panel
            bodyPanel.Dock = DockStyle.Fill;
            bodyPanel.BackColor = SystemColors.Control;
            Controls.Add(bodyPanel);
            bodyPanel.BringToFront();

            // Ready view controls
            folderLabel.AutoSize = true;
            folderLabel.Location = new Point(16, 16);
            bodyPanel.Controls.Add(folderLabel);

            folderBox.Bounds = new Rectangle(16, 36, 396, 23);
            bodyPanel.Controls.Add(folderBox);

            browseBtn.Bounds = new Rectangle(418, 35, 86, 25);
            browseBtn.UseVisualStyleBackColor = true;
            bodyPanel.Controls.Add(browseBtn);

            statusLabel.AutoSize = false;
            statusLabel.Bounds = new Rectangle(16, 68, 488, 19);
            statusLabel.AutoEllipsis = true;
            bodyPanel.Controls.Add(statusLabel);

            runningLabel.AutoSize = false;
            runningLabel.Bounds = new Rectangle(16, 89, 488, 19);
            runningLabel.Font = boldFont;
            runningLabel.ForeColor = Color.FromArgb(180, 32, 32);
            runningLabel.AutoEllipsis = true;
            bodyPanel.Controls.Add(runningLabel);

            summaryHeading.AutoSize = true;
            summaryHeading.Font = boldFont;
            summaryHeading.Location = new Point(16, 115);
            bodyPanel.Controls.Add(summaryHeading);

            summaryBody.AutoSize = false;
            summaryBody.Bounds = new Rectangle(16, 136, 488, 68);
            summaryBody.ForeColor = SystemColors.ControlText;
            bodyPanel.Controls.Add(summaryBody);

            // Working view controls
            workingLabel.AutoSize = false;
            workingLabel.Bounds = new Rectangle(16, 68, 488, 22);
            workingLabel.Font = boldFont;
            bodyPanel.Controls.Add(workingLabel);

            workingProgress.Bounds = new Rectangle(16, 94, 488, 20);
            workingProgress.Style = ProgressBarStyle.Marquee;
            workingProgress.MarqueeAnimationSpeed = 28;
            bodyPanel.Controls.Add(workingProgress);

            workingPathLabel.AutoSize = false;
            workingPathLabel.Bounds = new Rectangle(16, 124, 488, 20);
            workingPathLabel.ForeColor = SystemColors.GrayText;
            workingPathLabel.AutoEllipsis = true;
            bodyPanel.Controls.Add(workingPathLabel);

            // Finished view controls
            doneTitleLabel.AutoSize = false;
            doneTitleLabel.Bounds = new Rectangle(16, 24, 488, 24);
            doneTitleLabel.Font = doneFont;
            bodyPanel.Controls.Add(doneTitleLabel);

            doneMessageLabel.AutoSize = false;
            doneMessageLabel.Bounds = new Rectangle(16, 54, 488, 36);
            bodyPanel.Controls.Add(doneMessageLabel);

            doneHintLabel.AutoSize = false;
            doneHintLabel.Bounds = new Rectangle(16, 94, 488, 44);
            doneHintLabel.ForeColor = SystemColors.GrayText;
            bodyPanel.Controls.Add(doneHintLabel);

            launchCheck.AutoSize = true;
            launchCheck.Location = new Point(16, 148);
            launchCheck.UseVisualStyleBackColor = true;
            launchCheck.Checked = false;
            bodyPanel.Controls.Add(launchCheck);

            // Tab order & buttons
            AcceptButton = primaryBtn;
            CancelButton = closeBtn;
            folderBox.TabIndex = 0;
            browseBtn.TabIndex = 1;
            primaryBtn.TabIndex = 2;
            closeBtn.TabIndex = 3;

            // Events
            browseBtn.Click += delegate { ChooseFolder(); };
            primaryBtn.Click += async delegate
            {
                if (view == ViewState.Ready)
                    await Apply(false);
                else if (view == ViewState.Finished)
                    FinishAndClose();
            };
            closeBtn.Click += delegate { Close(); };
            diagnoseLink.LinkClicked += delegate { ShowDiagnostics(); };
            uninstallLink.LinkClicked += async delegate { await Apply(true); };
            licenseLink.LinkClicked += delegate { ShowLicenses(); };
            folderBox.TextChanged += delegate
            {
                StartBuildProbe(folderBox.Text.Trim());
                RefreshActions();
            };
            FormClosing += delegate(object sender, FormClosingEventArgs e)
            {
                if (view == ViewState.Working && e.CloseReason == CloseReason.UserClosing)
                    e.Cancel = true;
            };

            processPollTimer.Interval = 1500;
            processPollTimer.Tick += delegate
            {
                if (view != ViewState.Ready)
                    return;
                bool nowRunning = IsGameRunning(folderBox.Text.Trim());
                if (nowRunning != gameRunning)
                    RefreshActions();
            };
            processPollTimer.Start();

            Shown += async delegate
            {
                StartPosition = FormStartPosition.CenterScreen;
                string found = await Task.Run(() => FindGameFolder(Path.GetDirectoryName(Application.ExecutablePath)));
                if (IsDisposed)
                    return;
                searching = false;
                detectedFolder = found;
                if (folderBox.Text.Length == 0 && detectedFolder != null)
                {
                    autoFocusReady = true;
                    folderBox.Text = detectedFolder;
                    folderBox.SelectionStart = folderBox.TextLength;
                    folderBox.SelectionLength = 0;
                }
                else
                {
                    StartBuildProbe(folderBox.Text.Trim());
                }
                RefreshActions();
                if (view == ViewState.Ready && detectedFolder == null && folderBox.CanFocus)
                    folderBox.Focus();
            };

            StartPosition = FormStartPosition.CenterScreen;
            RefreshActions();
        }

        protected override void Dispose(bool disposing)
        {
            if (disposing)
            {
                processPollTimer.Stop();
                processPollTimer.Dispose();
                for (int i = 0; i < ownedResources.Count; i++)
                    ownedResources[i].Dispose();
                ownedResources.Clear();
            }
            base.Dispose(disposing);
        }

        private static void ConfigureLink(LinkLabel link)
        {
            link.AutoSize = true;
            link.LinkBehavior = LinkBehavior.HoverUnderline;
            link.LinkColor = SystemColors.HotTrack;
            link.ActiveLinkColor = SystemColors.HotTrack;
            link.VisitedLinkColor = SystemColors.HotTrack;
        }

        private void SetLanguage(bool english)
        {
            if (Ui.English == english)
                return;
            Ui.English = english;
            syncLangCombo = true;
            langCombo.SelectedIndex = english ? 1 : 0;
            syncLangCombo = false;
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
            if (autoFocusReady)
            {
                autoFocusReady = false;
                if (view == ViewState.Ready && primaryBtn.Enabled && primaryBtn.CanFocus)
                {
                    folderBox.SelectionStart = folderBox.TextLength;
                    folderBox.SelectionLength = 0;
                    primaryBtn.Focus();
                }
            }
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
            if (!HasGame(root))
                return false;
            return File.Exists(Path.Combine(root, @"addons\LfsPad\installation.json"));
        }

        private static bool IsGameRunning(string root)
        {
            if (String.IsNullOrWhiteSpace(root))
                return false;
            string expectedExe;
            try { expectedExe = Path.GetFullPath(Path.Combine(root, "LFS.exe")); }
            catch (ArgumentException) { return false; }
            Process[] games = Process.GetProcessesByName("LFS");
            for (int i = 0; i < games.Length; i++)
            {
                using (games[i])
                {
                    string procPath = null;
                    try { procPath = games[i].MainModule.FileName; }
                    catch { }
                    if (String.IsNullOrEmpty(procPath) ||
                        String.Equals(procPath, expectedExe, StringComparison.OrdinalIgnoreCase))
                    {
                        return true;
                    }
                }
            }
            return false;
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
                folderBox.Text.Trim());
            if (!String.IsNullOrWhiteSpace(picked))
                folderBox.Text = picked;
        }

        private void RefreshActions()
        {
            string root = folderBox.Text.Trim();
            bool valid = HasGame(root);
            bool installed = valid && HasInstallation(root);
            gameRunning = view == ViewState.Ready && valid && IsGameRunning(root);

            Text = Ui.T("LfsPad Kurulumu", "LfsPad Setup");
            headerTitleLabel.Text = "LfsPad " + Ui.VersionText;
            headerSubLabel.Text = Ui.T(
                "Live for Speed için oyun içi gamepad desteği (" + SupportedBuilds.Summary + ")",
                "Native gamepad support for Live for Speed (" + SupportedBuilds.Summary + ")");
            langCombo.Enabled = view == ViewState.Ready;

            // Visibility by state
            bool isReady = view == ViewState.Ready;
            bool isWorking = view == ViewState.Working;
            bool isFinished = view == ViewState.Finished;

            folderLabel.Visible = isReady;
            folderBox.Visible = isReady;
            browseBtn.Visible = isReady;
            statusLabel.Visible = isReady;
            runningLabel.Visible = isReady && gameRunning;
            summaryHeading.Visible = isReady;
            summaryBody.Visible = isReady;

            workingLabel.Visible = isWorking;
            workingProgress.Visible = isWorking;
            workingPathLabel.Visible = isWorking;

            doneTitleLabel.Visible = isFinished;
            doneMessageLabel.Visible = isFinished;
            doneHintLabel.Visible = isFinished;
            launchCheck.Visible = isFinished && !lastActionUninstall && valid;

            if (isReady)
            {
                folderLabel.Text = Ui.T("Oyun klasörü (LFS.exe):", "Game folder (LFS.exe):");
                browseBtn.Text = Ui.T("Göz at…", "Browse…");
                runningLabel.Text = Ui.T(
                    "Live for Speed şu an açık — devam etmeden önce kapatın.",
                    "Live for Speed is currently running — close it before continuing.");

                if (valid)
                {
                    if (!verifiedHashChecked)
                    {
                        statusLabel.ForeColor = SystemColors.GrayText;
                        statusLabel.Text = Ui.T("LFS.exe sürümü doğrulanıyor…", "Verifying LFS.exe build…");
                    }
                    else if (verifiedBuildVersion != null)
                    {
                        statusLabel.ForeColor = Color.FromArgb(16, 108, 48);
                        statusLabel.Text = installed
                            ? Ui.T("Doğrulandı: LFS " + verifiedBuildVersion + " — mevcut LfsPad kurulumu güncellenebilir.",
                                   "Verified: LFS " + verifiedBuildVersion + " — existing LfsPad installation can be updated.")
                            : (String.Equals(root, detectedFolder, StringComparison.OrdinalIgnoreCase)
                                ? Ui.T("Doğrulandı: LFS " + verifiedBuildVersion + " (otomatik bulundu, kuruluma hazır).",
                                       "Verified: LFS " + verifiedBuildVersion + " (detected automatically, ready to install).")
                                : Ui.T("Doğrulandı: LFS " + verifiedBuildVersion + " (kuruluma hazır).",
                                       "Verified: LFS " + verifiedBuildVersion + " (ready to install)."));
                    }
                    else
                    {
                        statusLabel.ForeColor = Color.FromArgb(156, 84, 0);
                        statusLabel.Text = Ui.T(
                            "Doğrulanmamış LFS.exe sürümü — yalnızca " + SupportedBuilds.Summary + " desteklenir.",
                            "Unverified LFS.exe build — only " + SupportedBuilds.Summary + " builds are supported.");
                    }
                }
                else
                {
                    statusLabel.ForeColor = SystemColors.GrayText;
                    statusLabel.Text = searching
                        ? Ui.T("Live for Speed klasörü aranıyor…", "Searching for Live for Speed…")
                        : Ui.T("LFS.exe dosyasının bulunduğu klasörü seçin (ör. C:\\LFS).",
                               "Select the folder containing LFS.exe (e.g. C:\\LFS).");
                }

                summaryHeading.Text = installed
                    ? Ui.T("Güncellemede yapılacaklar:", "What will be updated:")
                    : Ui.T("Kurulumda yapılacaklar:", "What will be installed:");
                summaryBody.Text = installed
                    ? Ui.T("• dxgi.dll dosyası güncel LfsPad sürümüyle değiştirilir (ayarlarınız korunur)\r\n• Gerekirse autoexec.lfs (/insim) ve cfg.txt (OutSim) ayarları tamamlanır\r\n• Önceki dosyalar addons\\LfsPad\\backups altına yedeklenir",
                           "• dxgi.dll is updated to the latest LfsPad release (your settings stay intact)\r\n• autoexec.lfs (/insim) and cfg.txt (OutSim) are configured if needed\r\n• Previous files are backed up under addons\\LfsPad\\backups")
                    : Ui.T("• Oyunla birlikte yüklenen dxgi.dll ve varsayılan LfsPad.ini kopyalanır\r\n• data\\script\\autoexec.lfs (/insim) ve cfg.txt (OutSim Mode 2) hazırlanır\r\n• Tüm mevcut dosyalar yedeklenir; istediğiniz zaman tek tıkla kaldırabilirsiniz",
                           "• Installs dxgi.dll and default LfsPad.ini into the game folder\r\n• Configures data\\script\\autoexec.lfs (/insim) and cfg.txt (OutSim Mode 2)\r\n• Backs up modified files so you can uninstall cleanly anytime");
            }
            else if (isWorking)
            {
                workingLabel.Text = workingHeadline;
                workingPathLabel.Text = Ui.T("Klasör: ", "Folder: ") + root;
            }
            else if (isFinished)
            {
                doneTitleLabel.Text = lastActionUninstall
                    ? Ui.T("LfsPad kaldırıldı", "LfsPad uninstalled")
                    : (lastActionUpdate ? Ui.T("LfsPad güncellendi", "LfsPad updated") : Ui.T("LfsPad kuruldu", "LfsPad installed"));
                doneMessageLabel.Text = finishedMessage;
                doneHintLabel.Text = lastActionUninstall
                    ? Ui.T("Oyun klasöründeki yedek dosyalar geri yüklendi. İstediğiniz zaman bu kurulum aracıyla yeniden kurabilirsiniz.",
                           "Backed-up files in your game folder were restored. You can reinstall anytime with this setup.")
                    : Ui.T("Live for Speed açıldığında Seçenekler → LfsPad sayfasına girin veya menüde LT + RT tuşlarını 350 ms basılı tutun.",
                           "Launch Live for Speed and open Options → LfsPad, or hold LT + RT for 350 ms in menus.");
                launchCheck.Text = Ui.T("Kapatırken Live for Speed'i başlat", "Launch Live for Speed on exit");
            }

            // Footer links and buttons
            diagnoseLink.Text = Ui.T("Tanılama / Onar", "Diagnose / Repair");
            uninstallLink.Text = Ui.T("Kaldır", "Uninstall");
            licenseLink.Text = Ui.T("Lisanslar", "Licenses");

            diagnoseLink.Visible = isReady && valid;
            uninstallLink.Visible = isReady && installed;
            uninstallLink.Enabled = !gameRunning;
            licenseLink.Visible = !isWorking;

            int linkX = 16;
            LinkLabel[] footerLinks = new LinkLabel[] { diagnoseLink, uninstallLink, licenseLink };
            for (int i = 0; i < footerLinks.Length; i++)
            {
                LinkLabel link = footerLinks[i];
                if (!link.Visible)
                    continue;
                link.Location = new Point(linkX, 16);
                linkX += link.PreferredWidth + 14;
            }

            closeBtn.Text = Ui.T("Kapat", "Close");
            closeBtn.Visible = !isFinished;
            closeBtn.Enabled = !isWorking;

            primaryBtn.Visible = !isWorking;
            if (isFinished)
            {
                primaryBtn.Text = Ui.T("Bitir", "Finish");
                primaryBtn.Enabled = true;
                primaryBtn.Location = new Point(408, 11);
                CancelButton = primaryBtn;
            }
            else
            {
                primaryBtn.Text = installed ? Ui.T("Güncelle", "Update") : Ui.T("Kur", "Install");
                primaryBtn.Enabled = isReady && valid && verifiedHashChecked && verifiedBuildVersion != null && !gameRunning;
                primaryBtn.Location = new Point(312, 11);
                CancelButton = closeBtn;
            }
        }

        private static bool HasUnsafePathChars(string value)
        {
            return String.IsNullOrWhiteSpace(value) ||
                value.IndexOfAny(Path.GetInvalidPathChars()) >= 0 ||
                value.Contains("\"");
        }

        private void FinishAndClose()
        {
            if (launchCheck.Visible && launchCheck.Checked)
            {
                string root = folderBox.Text.Trim();
                if (!HasUnsafePathChars(root))
                {
                    try
                    {
                        root = Path.GetFullPath(root);
                        string exePath = Path.Combine(root, "LFS.exe");
                        if (File.Exists(exePath))
                        {
                            LfsPadInstaller.AssertSafePath(root, true);
                            LfsPadInstaller.AssertSafePath(exePath, false);
                            var psi = new ProcessStartInfo(exePath);
                            psi.WorkingDirectory = root;
                            psi.UseShellExecute = false;
                            Process.Start(psi);
                        }
                    }
                    catch (Exception ex)
                    {
                        MessageBox.Show(this, ex.Message, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    }
                }
            }
            Close();
        }

        private async Task Apply(bool uninstall)
        {
            if (view != ViewState.Ready)
                return;
            try
            {
                string root = Path.GetFullPath(folderBox.Text.Trim());
                if (!HasGame(root))
                    throw new InvalidOperationException(Ui.T("Seçilen klasörde LFS.exe bulunamadı.", "LFS.exe was not found in the selected folder."));
                if (!uninstall && (!verifiedHashChecked || verifiedBuildVersion == null))
                    throw new InvalidOperationException(Ui.T(
                        "Kurulum yalnızca doğrulanmış " + SupportedBuilds.Summary + " sürümlerini kurar.",
                        "Setup only installs onto verified LFS " + SupportedBuilds.Summary + " builds."));
                if (IsGameRunning(root))
                {
                    RefreshActions();
                    throw new InvalidOperationException(Ui.T(
                        "Live for Speed açık. Oyunu kapatıp tekrar deneyin.",
                        "Close Live for Speed before continuing."));
                }
                if (uninstall && MessageBox.Show(this, Ui.T("Bu klasördeki LfsPad kaldırılsın mı?", "Uninstall LfsPad from this folder?"),
                    "LfsPad", MessageBoxButtons.YesNo, MessageBoxIcon.Question,
                    MessageBoxDefaultButton.Button2) != DialogResult.Yes)
                    return;

                bool isUpdate = !uninstall && HasInstallation(root);
                lastActionUninstall = uninstall;
                lastActionUpdate = isUpdate;
                launchCheck.Checked = false;
                workingHeadline = uninstall
                    ? Ui.T("LfsPad kaldırılıyor…", "Uninstalling LfsPad…")
                    : (isUpdate ? Ui.T("LfsPad güncelleniyor…", "Updating LfsPad…") : Ui.T("LfsPad kuruluyor…", "Installing LfsPad…"));

                view = ViewState.Working;
                RefreshActions();
                UseWaitCursor = true;
                string result = await Task.Run(() => RunOperation(root, uninstall));
                finishedMessage = result;
                view = ViewState.Finished;
                RefreshActions();
                primaryBtn.Focus();
            }
            catch (Exception exception)
            {
                view = ViewState.Ready;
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
            using (var boxFont = new Font("Consolas", 8.75f))
            using (var dialog = new Form
            {
                Text = Ui.T("Üçüncü taraf lisansları", "Third-party licenses"),
                StartPosition = FormStartPosition.CenterParent,
                ClientSize = new Size(620, 440),
                BackColor = SystemColors.Control,
                MinimizeBox = false,
                MaximizeBox = false,
                FormBorderStyle = FormBorderStyle.FixedDialog,
                Font = SystemFonts.MessageBoxFont,
                Icon = this.Icon
            })
            {
                var textHost = new Panel
                {
                    Dock = DockStyle.Fill,
                    BackColor = SystemColors.Window,
                    Padding = new Padding(10, 8, 8, 8)
                };
                var box = new TextBox
                {
                    Text = text.ToString(),
                    ReadOnly = true,
                    Multiline = true,
                    ScrollBars = ScrollBars.Vertical,
                    Dock = DockStyle.Fill,
                    BackColor = SystemColors.Window,
                    Font = boxFont,
                    BorderStyle = BorderStyle.None
                };
                textHost.Controls.Add(box);
                var bottom = new Panel { Dock = DockStyle.Bottom, Height = 46, BackColor = SystemColors.Control };
                bottom.Paint += delegate(object s, PaintEventArgs pe)
                {
                    using (var pen = new Pen(Color.FromArgb(217, 217, 217)))
                        pe.Graphics.DrawLine(pen, 0, 0, bottom.Width, 0);
                };
                var close = new Button { Text = Ui.T("Kapat", "Close"), Size = new Size(88, 26), Location = new Point(518, 10), UseVisualStyleBackColor = true };
                close.Click += delegate { dialog.Close(); };
                bottom.Controls.Add(close);
                dialog.AcceptButton = close;
                dialog.CancelButton = close;
                dialog.Controls.Add(textHost);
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
            string root = folderBox.Text.Trim();
            if (!HasGame(root))
                return;
            byte[] dllBytes = GetResourceBytes("dxgi.dll");
            DiagnosticReport report = LfsPadInstaller.Diagnose(root, dllBytes, Ui.English);

            bool diagRunning = IsGameRunning(root);
            using (var boxFont = new Font("Consolas", 8.75f))
            using (var runningFont = new Font(SystemFonts.MessageBoxFont, FontStyle.Bold))
            using (var diagPoll = new System.Windows.Forms.Timer { Interval = 1500 })
            using (var dialog = new Form
            {
                Text = Ui.T("LfsPad Tanılama ve Onarım", "LfsPad Diagnostics & Repair"),
                StartPosition = FormStartPosition.CenterParent,
                ClientSize = new Size(740, 440),
                BackColor = SystemColors.Control,
                MinimizeBox = false,
                MaximizeBox = false,
                FormBorderStyle = FormBorderStyle.FixedDialog,
                Font = SystemFonts.MessageBoxFont,
                Icon = this.Icon
            })
            {
                var runningBanner = new Label
                {
                    Text = Ui.T("Live for Speed şu an açık — Onar ve Yedekten Yükle için oyunu kapatın.",
                                "Live for Speed is running — close it to repair or restore config."),
                    Dock = DockStyle.Top,
                    Height = 26,
                    Padding = new Padding(12, 5, 12, 0),
                    Font = runningFont,
                    ForeColor = Color.FromArgb(180, 32, 32),
                    BackColor = SystemColors.Control,
                    Visible = diagRunning
                };
                var textHost = new Panel
                {
                    Dock = DockStyle.Fill,
                    BackColor = SystemColors.Window,
                    Padding = new Padding(10, 8, 8, 8)
                };
                var box = new TextBox
                {
                    Text = report.FormatSummary(Ui.English),
                    ReadOnly = true,
                    Multiline = true,
                    ScrollBars = ScrollBars.Vertical,
                    Dock = DockStyle.Fill,
                    BackColor = SystemColors.Window,
                    Font = boxFont,
                    BorderStyle = BorderStyle.None
                };
                textHost.Controls.Add(box);
                var bottom = new Panel { Dock = DockStyle.Bottom, Height = 46, BackColor = SystemColors.Control };
                bottom.Paint += delegate(object s, PaintEventArgs pe)
                {
                    using (var pen = new Pen(Color.FromArgb(217, 217, 217)))
                        pe.Graphics.DrawLine(pen, 0, 0, bottom.Width, 0);
                };
                var repairBtn = new Button
                {
                    Text = Ui.T("Kurulumu Onar", "Repair Installation"),
                    Size = new Size(134, 26),
                    Location = new Point(12, 10),
                    Enabled = report.CanRepair && !diagRunning,
                    UseVisualStyleBackColor = true
                };
                var backupBtn = new Button
                {
                    Text = Ui.T("Ayarları Yedekle", "Backup Config"),
                    Size = new Size(122, 26),
                    Location = new Point(154, 10),
                    Enabled = File.Exists(Path.Combine(root, "LfsPad.ini")),
                    UseVisualStyleBackColor = true
                };
                var restoreBtn = new Button
                {
                    Text = Ui.T("Yedekten Yükle", "Restore Config"),
                    Size = new Size(122, 26),
                    Location = new Point(284, 10),
                    Enabled = !diagRunning,
                    UseVisualStyleBackColor = true
                };
                var logBtn = new Button
                {
                    Text = File.Exists(report.LogPath) ? Ui.T("Günlüğü Aç", "Open Log") : Ui.T("Klasörü Aç", "Open Folder"),
                    Size = new Size(110, 26),
                    Location = new Point(414, 10),
                    UseVisualStyleBackColor = true
                };
                var close = new Button
                {
                    Text = Ui.T("Kapat", "Close"),
                    Size = new Size(88, 26),
                    Location = new Point(640, 10),
                    UseVisualStyleBackColor = true
                };
                Action syncDiagButtons = delegate
                {
                    runningBanner.Visible = diagRunning;
                    repairBtn.Enabled = report.CanRepair && !diagRunning;
                    restoreBtn.Enabled = !diagRunning;
                    backupBtn.Enabled = File.Exists(Path.Combine(root, "LfsPad.ini"));
                    logBtn.Text = File.Exists(report.LogPath) ? Ui.T("Günlüğü Aç", "Open Log") : Ui.T("Klasörü Aç", "Open Folder");
                };
                diagPoll.Tick += delegate
                {
                    bool nowRunning = IsGameRunning(root);
                    if (nowRunning != diagRunning)
                    {
                        diagRunning = nowRunning;
                        syncDiagButtons();
                    }
                };
                dialog.FormClosed += delegate { diagPoll.Stop(); };
                diagPoll.Start();
                repairBtn.Click += delegate
                {
                    if (IsGameRunning(root))
                    {
                        diagRunning = true;
                        syncDiagButtons();
                        MessageBox.Show(dialog, Ui.T("Live for Speed açık. Oyunu kapatıp tekrar deneyin.", "Close Live for Speed before continuing."),
                            dialog.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        return;
                    }
                    try
                    {
                        InstallResult res = LfsPadInstaller.InstallOrUpdate(root, CreateEmbeddedPayload(), Ui.English, true);
                        report = LfsPadInstaller.Diagnose(root, dllBytes, Ui.English);
                        box.Text = report.FormatSummary(Ui.English);
                        diagRunning = IsGameRunning(root);
                        syncDiagButtons();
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
                    if (IsGameRunning(root))
                    {
                        diagRunning = true;
                        syncDiagButtons();
                        MessageBox.Show(dialog, Ui.T("Live for Speed açık. Oyunu kapatıp tekrar deneyin.", "Close Live for Speed before continuing."),
                            dialog.Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
                        return;
                    }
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
                                diagRunning = IsGameRunning(root);
                                syncDiagButtons();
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
                        string explorerPath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "explorer.exe");
                        if (File.Exists(report.LogPath) && !HasUnsafePathChars(report.LogPath))
                        {
                            LfsPadInstaller.AssertSafePath(report.LogPath, false);
                            Process.Start(new ProcessStartInfo(explorerPath, "/select,\"" + report.LogPath + "\"")
                            {
                                UseShellExecute = false
                            });
                        }
                        else if (Directory.Exists(report.GameDirectory) && !HasUnsafePathChars(report.GameDirectory))
                        {
                            LfsPadInstaller.AssertSafePath(report.GameDirectory, true);
                            Process.Start(new ProcessStartInfo(explorerPath, "\"" + report.GameDirectory + "\"")
                            {
                                UseShellExecute = false
                            });
                        }
                    }
                    catch { }
                };
                close.Click += delegate { dialog.Close(); };
                bottom.Controls.Add(repairBtn);
                bottom.Controls.Add(backupBtn);
                bottom.Controls.Add(restoreBtn);
                bottom.Controls.Add(logBtn);
                bottom.Controls.Add(close);
                dialog.AcceptButton = close;
                dialog.CancelButton = close;
                dialog.Controls.Add(textHost);
                dialog.Controls.Add(runningBanner);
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
