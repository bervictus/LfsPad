using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace LfsPadSetup
{
    public enum InstallOutcome
    {
        Installed,
        Updated,
        AlreadyInstalled,
        Repaired,
        Uninstalled
    }

    public sealed class InstallResult
    {
        public InstallOutcome Outcome;
        public string BackupDirectory;
        public string BuildVersion;
        public string Message;
    }

    public enum DiagnosticStatus
    {
        Ok,
        Warning,
        Error
    }

    public sealed class DiagnosticItem
    {
        public DiagnosticStatus Status;
        public string Label;
        public string Detail;
    }

    public sealed class DiagnosticReport
    {
        public string GameDirectory;
        public string BuildVersion;
        public string LogPath;
        public string LogTail;
        public bool CanRepair;
        public readonly List<DiagnosticItem> Items = new List<DiagnosticItem>();

        public string FormatSummary(bool english)
        {
            var sb = new StringBuilder();
            sb.AppendLine((english ? "Folder: " : "Klasör: ") + GameDirectory);
            sb.AppendLine();
            for (int i = 0; i < Items.Count; i++)
            {
                DiagnosticItem item = Items[i];
                string tag = item.Status == DiagnosticStatus.Ok ? "[OK] "
                    : (item.Status == DiagnosticStatus.Warning ? (english ? "[WARN] " : "[UYARI] ")
                    : (english ? "[ERR] " : "[HATA] "));
                sb.Append(tag).Append(item.Label).Append(": ").AppendLine(item.Detail);
            }
            if (!String.IsNullOrEmpty(LogTail))
            {
                sb.AppendLine();
                sb.AppendLine(english ? "--- Recent LfsPad.log lines ---" : "--- Son LfsPad.log satırları ---");
                sb.AppendLine(LogTail);
            }
            return sb.ToString();
        }
    }

    public sealed class PayloadProvider
    {
        private readonly Func<string, byte[]> reader;

        public PayloadProvider(Func<string, byte[]> reader)
        {
            if (reader == null)
                throw new ArgumentNullException("reader");
            this.reader = reader;
        }

        public byte[] ReadBytes(string name)
        {
            byte[] data = reader(name);
            if (data == null || data.Length == 0)
                throw new InvalidOperationException("Missing setup payload: " + name);
            return data;
        }

        public byte[] TryReadBytes(string name)
        {
            return reader(name);
        }

        public static PayloadProvider FromDirectory(string directory)
        {
            string fullRoot = Path.GetFullPath(directory);
            return new PayloadProvider(delegate(string name)
            {
                string direct = Path.Combine(fullRoot, name);
                if (File.Exists(direct))
                    return File.ReadAllBytes(direct);
                string inTools = Path.Combine(Path.Combine(fullRoot, "tools"), name);
                if (File.Exists(inTools))
                    return File.ReadAllBytes(inTools);
                return null;
            });
        }
    }

    internal sealed class InstallationRecord
    {
        internal string GameDirectory = "";
        internal string BackupDirectory = "";
        internal bool ScriptChanged;
        internal bool OutSimChanged;
        internal string InstalledHash = "";
        internal string PreviousHash = "";
        internal string Loader = "";
        internal bool HasLoader;
        internal bool HasScriptChanged;

        internal string ToJson()
        {
            var sb = new StringBuilder();
            sb.AppendLine("{");
            sb.Append("  \"GameDirectory\": \"").Append(EscapeJson(GameDirectory)).AppendLine("\",");
            sb.Append("  \"BackupDirectory\": \"").Append(EscapeJson(BackupDirectory)).AppendLine("\",");
            sb.Append("  \"ScriptChanged\": ").Append(ScriptChanged ? "true" : "false").AppendLine(",");
            sb.Append("  \"OutSimChanged\": ").Append(OutSimChanged ? "true" : "false").AppendLine(",");
            sb.Append("  \"InstalledHash\": \"").Append(EscapeJson(InstalledHash)).AppendLine("\",");
            sb.Append("  \"PreviousHash\": \"").Append(EscapeJson(PreviousHash)).AppendLine("\",");
            sb.Append("  \"Loader\": \"").Append(EscapeJson(Loader)).AppendLine("\"");
            sb.Append("}");
            return sb.ToString();
        }

        private static string EscapeJson(string s)
        {
            if (s == null) return "";
            var sb = new StringBuilder(s.Length + 8);
            for (int i = 0; i < s.Length; i++)
            {
                char c = s[i];
                if (c == '\\') sb.Append("\\\\");
                else if (c == '"') sb.Append("\\\"");
                else if (c == '\r') sb.Append("\\r");
                else if (c == '\n') sb.Append("\\n");
                else if (c == '\t') sb.Append("\\t");
                else if (c < 0x20) sb.AppendFormat(CultureInfo.InvariantCulture, "\\u{0:x4}", (int)c);
                else sb.Append(c);
            }
            return sb.ToString();
        }

        internal static InstallationRecord ParseJson(string json)
        {
            if (String.IsNullOrWhiteSpace(json))
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            int idx = 0;
            SkipWs(json, ref idx);
            if (idx >= json.Length || json[idx] != '{')
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            idx++;
            var rec = new InstallationRecord();
            SkipWs(json, ref idx);
            while (idx < json.Length && json[idx] != '}')
            {
                string key = ReadJsonString(json, ref idx);
                SkipWs(json, ref idx);
                if (idx >= json.Length || json[idx] != ':')
                    throw new InvalidOperationException("Invalid LfsPad installation record.");
                idx++;
                SkipWs(json, ref idx);
                if (String.Equals(key, "ScriptChanged", StringComparison.Ordinal))
                {
                    rec.ScriptChanged = ReadJsonBool(json, ref idx);
                    rec.HasScriptChanged = true;
                }
                else if (String.Equals(key, "OutSimChanged", StringComparison.Ordinal))
                {
                    rec.OutSimChanged = ReadJsonBool(json, ref idx);
                }
                else
                {
                    string val = ReadJsonString(json, ref idx);
                    if (String.Equals(key, "GameDirectory", StringComparison.Ordinal)) rec.GameDirectory = val;
                    else if (String.Equals(key, "BackupDirectory", StringComparison.Ordinal)) rec.BackupDirectory = val;
                    else if (String.Equals(key, "InstalledHash", StringComparison.Ordinal)) rec.InstalledHash = val;
                    else if (String.Equals(key, "PreviousHash", StringComparison.Ordinal)) rec.PreviousHash = val;
                    else if (String.Equals(key, "Loader", StringComparison.Ordinal))
                    {
                        rec.Loader = val;
                        rec.HasLoader = true;
                    }
                    else
                    {
                        // Ignore extra string fields if any
                    }
                }
                SkipWs(json, ref idx);
                if (idx < json.Length && json[idx] == ',')
                {
                    idx++;
                    SkipWs(json, ref idx);
                    continue;
                }
                if (idx < json.Length && json[idx] == '}')
                    break;
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            }
            if (idx >= json.Length || json[idx] != '}')
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            return rec;
        }

        private static void SkipWs(string s, ref int idx)
        {
            while (idx < s.Length && Char.IsWhiteSpace(s[idx])) idx++;
        }

        private static bool ReadJsonBool(string s, ref int idx)
        {
            if (idx + 4 <= s.Length && String.Compare(s, idx, "true", 0, 4, StringComparison.Ordinal) == 0)
            {
                idx += 4;
                return true;
            }
            if (idx + 5 <= s.Length && String.Compare(s, idx, "false", 0, 5, StringComparison.Ordinal) == 0)
            {
                idx += 5;
                return false;
            }
            throw new InvalidOperationException("Invalid LfsPad installation record.");
        }

        private static string ReadJsonString(string s, ref int idx)
        {
            if (idx >= s.Length || s[idx] != '"')
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            idx++;
            var sb = new StringBuilder();
            while (idx < s.Length)
            {
                char c = s[idx++];
                if (c == '"')
                    return sb.ToString();
                if (c == '\\')
                {
                    if (idx >= s.Length)
                        throw new InvalidOperationException("Invalid LfsPad installation record.");
                    char e = s[idx++];
                    if (e == '"' || e == '\\' || e == '/') sb.Append(e);
                    else if (e == 'b') sb.Append('\b');
                    else if (e == 'f') sb.Append('\f');
                    else if (e == 'n') sb.Append('\n');
                    else if (e == 'r') sb.Append('\r');
                    else if (e == 't') sb.Append('\t');
                    else if (e == 'u' && idx + 4 <= s.Length)
                    {
                        int code;
                        if (!Int32.TryParse(s.Substring(idx, 4), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out code))
                            throw new InvalidOperationException("Invalid LfsPad installation record.");
                        sb.Append((char)code);
                        idx += 4;
                    }
                    else
                        throw new InvalidOperationException("Invalid LfsPad installation record.");
                }
                else
                {
                    sb.Append(c);
                }
            }
            throw new InvalidOperationException("Invalid LfsPad installation record.");
        }
    }

    public static class LfsPadInstaller
    {
        private sealed class GameText
        {
            internal string Text;
            internal Encoding Encoding;
        }

        private sealed class LoadedInstallation
        {
            internal InstallationRecord Record;
            internal string CurrentHash;
            internal bool Legacy;
        }

        private static readonly Regex Hex64Regex = new Regex("^[A-Fa-f0-9]{64}$", RegexOptions.Compiled);
        private static readonly Regex InSimLineRegex = new Regex(
            @"(?im)^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*/insim(?=[ \t\r\n]|$)([^\r\n]*)",
            RegexOptions.Compiled);
        private static readonly Regex InSimArgsRegex = new Regex(
            @"^[ \t]*([0-9]+)[ \t]*(?://.*)?$",
            RegexOptions.Compiled);
        private static readonly Regex GeneralHeaderRegex = new Regex(
            @"(?im)^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*\[General\][^\r\n]*(?:\r?\n|$)",
            RegexOptions.Compiled);
        private static readonly Regex AnySectionRegex = new Regex(
            @"(?m)^[ \t]*\[",
            RegexOptions.Compiled);
        private static readonly Regex GeneralKeySectionRegex = new Regex(
            @"^(?:\uFEFF|\xEF\xBB\xBF)?[ \t]*\[([^\]]+)\]",
            RegexOptions.Compiled);
        private static readonly Regex OwnedInSimRemovalRegex = new Regex(
            @"(?m)^// LfsPad state connection\r?\n/insim [0-9]{1,5}(?:\r?\n|$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimModeZeroRegex = new Regex(
            @"(?im)^OutSim Mode[ \t]+0[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimDelayRegex = new Regex(
            @"(?im)^OutSim Delay[ \t]+\d+[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimEmptyIpRegex = new Regex(
            @"(?im)^OutSim IP(?:[ \t]+0\.0\.0\.0)?[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimPortZeroRegex = new Regex(
            @"(?im)^OutSim Port[ \t]+0[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimOptsZeroRegex = new Regex(
            @"(?im)^OutSim Opts[ \t]+0[ \t]*(?=\r?$)",
            RegexOptions.Compiled);
        private static readonly Regex OutSimModeTwoRegex = new Regex(
            @"(?im)^OutSim Mode[ \t]+2[ \t]*(?=\r?$)",
            RegexOptions.Compiled);

        public static string EnableDefaultOutSim(string text)
        {
            if (String.IsNullOrEmpty(text) || !OutSimModeZeroRegex.IsMatch(text))
                return text;
            string updated = OutSimModeZeroRegex.Replace(text, "OutSim Mode 2");
            updated = OutSimDelayRegex.Replace(updated, "OutSim Delay 1");
            updated = OutSimEmptyIpRegex.Replace(updated, "OutSim IP 127.0.0.1");
            updated = OutSimPortZeroRegex.Replace(updated, "OutSim Port 30001");
            updated = OutSimOptsZeroRegex.Replace(updated, "OutSim Opts 1ff");
            return updated;
        }

        public static string DisableOwnedOutSim(string text)
        {
            if (String.IsNullOrEmpty(text))
                return text;
            return OutSimModeTwoRegex.Replace(text, "OutSim Mode 0");
        }

        private static string Msg(bool english, string tr, string en)
        {
            return english ? en : tr;
        }

        public static string DetectGameBuild(string gameDirectory)
        {
            if (String.IsNullOrWhiteSpace(gameDirectory))
                return null;
            try
            {
                string exePath = Path.Combine(gameDirectory, "LFS.exe");
                if (!File.Exists(exePath))
                    return null;
                string hash = Sha256Hex(exePath);
                for (int i = 0; i < SupportedBuilds.All.Length; i++)
                {
                    if (String.Equals(SupportedBuilds.All[i].Hash, hash, StringComparison.OrdinalIgnoreCase))
                        return SupportedBuilds.All[i].Version;
                }
            }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
            return null;
        }

        internal static string Sha256Hex(string filePath)
        {
            using (var sha = SHA256.Create())
            using (var fs = File.Open(filePath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            {
                return BitConverter.ToString(sha.ComputeHash(fs)).Replace("-", "");
            }
        }

        internal static string Sha256HexBytes(byte[] bytes)
        {
            using (var sha = SHA256.Create())
            {
                return BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-", "");
            }
        }

        public static void AssertSafePath(string path, bool expectDirectory)
        {
            string current = Path.GetFullPath(path);
            bool expectDir = expectDirectory;
            while (!String.IsNullOrEmpty(current))
            {
                try
                {
                    FileAttributes attr = File.GetAttributes(current);
                    if ((attr & FileAttributes.ReparsePoint) != 0)
                        throw new InvalidOperationException("Reparse point in installation path: " + current);
                    bool isDir = (attr & FileAttributes.Directory) != 0;
                    if (isDir != expectDir)
                        throw new InvalidOperationException("Unexpected file type: " + current);
                }
                catch (FileNotFoundException) { }
                catch (DirectoryNotFoundException) { }
                expectDir = true;
                current = Path.GetDirectoryName(current);
            }
        }

        public static void AssertWin32Dll(string dllPath)
        {
            using (var fs = File.OpenRead(dllPath))
            using (var reader = new BinaryReader(fs))
            {
                if (fs.Length < 64 || reader.ReadUInt16() != 0x5A4D)
                    throw new InvalidOperationException("Package DLL is invalid.");
                fs.Position = 60;
                int peOffset = reader.ReadInt32();
                if (peOffset < 64 || peOffset > fs.Length - 26)
                    throw new InvalidOperationException("Package DLL is invalid.");
                fs.Position = peOffset;
                if (reader.ReadUInt32() != 0x4550 || reader.ReadUInt16() != 0x014C)
                    throw new InvalidOperationException("Package must contain a 32-bit Windows DLL.");
                fs.Position = peOffset + 22;
                ushort chars = reader.ReadUInt16();
                ushort optMagic = reader.ReadUInt16();
                if ((chars & 0x2000) == 0 || optMagic != 0x010B)
                    throw new InvalidOperationException("Package must contain a 32-bit Windows DLL.");
            }
        }

        private static FileStream OpenInstallationLock(string root, bool english)
        {
            if (String.IsNullOrEmpty(root) || !Directory.Exists(root))
                throw new InvalidOperationException(Msg(english, "LFS klasörü bulunamadı.", "LFS directory not found."));
            AssertSafePath(root, true);
            string lockPath = Path.Combine(root, ".LfsPad-operation.lock");
            AssertSafePath(lockPath, false);
            var lockStream = new FileStream(lockPath, FileMode.OpenOrCreate, FileAccess.ReadWrite,
                FileShare.None, 1, FileOptions.DeleteOnClose);
            try
            {
                string expectedExe = Path.Combine(root, "LFS.exe");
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
                            throw new InvalidOperationException(Msg(english,
                                "LFS açık. Oyunu kapatıp tekrar dene.",
                                "Close LFS before changing the installation."));
                        }
                    }
                }
                string[] checkedFiles = new[]
                {
                    "LFS.exe",
                    "dxgi.dll",
                    "LfsPad.ini",
                    "cfg.txt",
                    @"data\script\autoexec.lfs",
                    @"addons\LfsPad\installation.json"
                };
                for (int i = 0; i < checkedFiles.Length; i++)
                    AssertSafePath(Path.Combine(root, checkedFiles[i]), false);
                return lockStream;
            }
            catch
            {
                lockStream.Dispose();
                throw;
            }
        }

        private static GameText ReadGameText(string filePath)
        {
            Encoding enc = Encoding.GetEncoding(28591);
            byte[] bytes = File.Exists(filePath) ? File.ReadAllBytes(filePath) : new byte[0];
            if (bytes.Length >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE)
                enc = Encoding.Unicode;
            else if (bytes.Length >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF)
                enc = Encoding.BigEndianUnicode;
            string text = bytes.Length > 0 ? enc.GetString(bytes) : "";
            return new GameText { Text = text, Encoding = enc };
        }

        private static int? GetStartupInSimPort(string text, bool english)
        {
            MatchCollection matches = InSimLineRegex.Matches(text);
            int? port = null;
            for (int i = 0; i < matches.Count; i++)
            {
                string args = matches[i].Groups[1].Value;
                Match m = InSimArgsRegex.Match(args);
                int candidate;
                if (!m.Success || !Int32.TryParse(m.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out candidate) ||
                    candidate < 1 || candidate > 65535)
                {
                    throw new InvalidOperationException(Msg(english,
                        "autoexec.lfs dosyasındaki InSim portu geçersiz. /insim komutunda 1 ile 65535 arasında bir port kullan.",
                        "The InSim port in autoexec.lfs is invalid. Use a port from 1 to 65535 after /insim."));
                }
                port = candidate;
            }
            return port;
        }

        private static string SetLfsPadInSimPort(string text, int port)
        {
            string line = "InSimPort=" + port.ToString(CultureInfo.InvariantCulture);
            Match eolMatch = Regex.Match(text, @"\r?\n");
            string eol = eolMatch.Success ? eolMatch.Value : Environment.NewLine;
            Match general = GeneralHeaderRegex.Match(text);
            if (!general.Success)
            {
                if (port == 29999)
                    return text;
                if (text.Length > 0 && !text.EndsWith("\n", StringComparison.Ordinal))
                    text += eol;
                return text + "[General]" + eol + line + eol;
            }
            int offset = general.Index + general.Length;
            string remaining = text.Substring(offset);
            Match next = AnySectionRegex.Match(remaining);
            int bodyLength = next.Success ? next.Index : remaining.Length;
            string body = remaining.Substring(0, bodyLength);
            Regex keyPattern = new Regex(@"(?im)^[ \t]*InSimPort[ \t]*=[^\r\n]*");
            if (keyPattern.IsMatch(body))
            {
                body = keyPattern.Replace(body, line, 1);
            }
            else if (port != 29999)
            {
                if (!general.Value.EndsWith("\n", StringComparison.Ordinal))
                    line = eol + line;
                body = line + eol + body;
            }
            return text.Substring(0, offset) + body + remaining.Substring(bodyLength);
        }

        private static int GetLfsPadGeneralInt(string root, string key, int defaultValue)
        {
            string iniPath = Path.Combine(root, "LfsPad.ini");
            AssertSafePath(iniPath, false);
            bool inGeneral = false;
            Regex keyPattern = new Regex(@"^[ \t]*" + Regex.Escape(key) + @"[ \t]*=[ \t]*([+-]?[0-9]+)");
            string[] lines = Regex.Split(ReadGameText(iniPath).Text, @"\r?\n");
            for (int i = 0; i < lines.Length; i++)
            {
                string line = lines[i];
                Match sec = GeneralKeySectionRegex.Match(line);
                if (sec.Success)
                {
                    if (inGeneral)
                        break;
                    inGeneral = String.Equals(sec.Groups[1].Value, "General", StringComparison.Ordinal);
                }
                if (inGeneral)
                {
                    Match valMatch = keyPattern.Match(line);
                    if (valMatch.Success)
                    {
                        int parsed;
                        return Int32.TryParse(valMatch.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out parsed)
                            ? parsed : 0;
                    }
                }
            }
            return defaultValue;
        }

        private static string NewBackupFolder(string root, string prefix)
        {
            string name = (prefix ?? "") + DateTime.Now.ToString("yyyyMMdd-HHmmss", CultureInfo.InvariantCulture) +
                "-" + Guid.NewGuid().ToString("N");
            string backup = Path.Combine(root, @"addons\LfsPad\backups\" + name);
            AssertSafePath(backup, true);
            Directory.CreateDirectory(backup);
            return Path.GetFullPath(backup);
        }

        private static void SetInstallationFile(string staged, string destination)
        {
            if (File.Exists(destination))
            {
                string backup = Path.Combine(Path.GetDirectoryName(staged), Guid.NewGuid().ToString("N") + ".old");
                File.Replace(staged, destination, backup);
            }
            else
            {
                File.Move(staged, destination);
            }
        }

        private static void SetInstallationFiles(string root, string backup,
            List<KeyValuePair<string, string>> changes, bool newLoader)
        {
            var applied = new List<string>();
            try
            {
                for (int i = 0; i < changes.Count; i++)
                {
                    string relative = changes[i].Key;
                    string staged = changes[i].Value;
                    string destination = Path.Combine(root, relative);
                    string saved = Path.Combine(Path.Combine(backup, "before"), relative);
                    AssertSafePath(destination, false);
                    string destDir = Path.GetDirectoryName(destination);
                    if (!String.IsNullOrEmpty(destDir))
                        Directory.CreateDirectory(destDir);
                    if (newLoader && String.Equals(relative, "dxgi.dll", StringComparison.OrdinalIgnoreCase))
                    {
                        File.Move(staged, destination);
                    }
                    else if (File.Exists(destination))
                    {
                        string savedDir = Path.GetDirectoryName(saved);
                        if (!String.IsNullOrEmpty(savedDir))
                            Directory.CreateDirectory(savedDir);
                        if (staged != null)
                            File.Replace(staged, destination, saved);
                        else
                            File.Move(destination, saved);
                    }
                    else if (staged != null)
                    {
                        File.Move(staged, destination);
                    }
                    else
                    {
                        continue;
                    }
                    applied.Add(relative);
                }
            }
            catch
            {
                for (int i = applied.Count - 1; i >= 0; i--)
                {
                    string relative = applied[i];
                    string destination = Path.Combine(root, relative);
                    string saved = Path.Combine(Path.Combine(backup, "before"), relative);
                    try
                    {
                        if (File.Exists(saved))
                            SetInstallationFile(saved, destination);
                        else if (File.Exists(destination))
                            File.Delete(destination);
                    }
                    catch { }
                }
                throw;
            }
        }

        private static void RemoveOldBackups(string root, string keepBackupDirectory, int maxUpdateBackups)
        {
            string backupsDir = Path.Combine(root, @"addons\LfsPad\backups");
            if (!Directory.Exists(backupsDir))
                return;
            AssertSafePath(backupsDir, true);
            string keep = !String.IsNullOrEmpty(keepBackupDirectory)
                ? Path.GetFullPath(keepBackupDirectory).TrimEnd('\\') : "";
            var candidates = new List<DirectoryInfo>();
            string[] dirs = Directory.GetDirectories(backupsDir);
            for (int i = 0; i < dirs.Length; i++)
            {
                var info = new DirectoryInfo(dirs[i]);
                if ((info.Attributes & FileAttributes.ReparsePoint) != 0)
                    continue;
                if (!Regex.IsMatch(info.Name, @"^(update|worker|repair)-"))
                    continue;
                string full = Path.GetFullPath(info.FullName).TrimEnd('\\');
                if (!String.IsNullOrEmpty(keep) && String.Equals(full, keep, StringComparison.OrdinalIgnoreCase))
                    continue;
                candidates.Add(info);
            }
            if (candidates.Count <= maxUpdateBackups)
                return;
            candidates.Sort(delegate(DirectoryInfo a, DirectoryInfo b)
            {
                int cmp = b.LastWriteTimeUtc.CompareTo(a.LastWriteTimeUtc);
                return cmp != 0 ? cmp : String.CompareOrdinal(b.Name, a.Name);
            });
            for (int i = maxUpdateBackups; i < candidates.Count; i++)
            {
                try
                {
                    AssertSafePath(candidates[i].FullName, true);
                    Directory.Delete(candidates[i].FullName, true);
                }
                catch { }
            }
        }

        private static void AddUpdateWorkerChanges(string root, PayloadProvider payload, string backup,
            List<KeyValuePair<string, string>> changes)
        {
            byte[] updateScript = payload.TryReadBytes("update.ps1");
            if (updateScript == null)
                return;
            string target = Path.Combine(root, @"addons\LfsPad\update");
            AssertSafePath(target, true);
            Directory.CreateDirectory(target);
            string[] files = new[] { "install-common.ps1", "install.ps1", "update.ps1" };
            for (int i = 0; i < files.Length; i++)
            {
                string name = files[i];
                byte[] content = payload.ReadBytes(name);
                string staged = Path.Combine(backup, name + ".new");
                File.WriteAllBytes(staged, content);
                changes.Add(new KeyValuePair<string, string>(@"addons\LfsPad\update\" + name, staged));
            }
        }

        private static LoadedInstallation ReadInstallation(string root, string manifestPath, bool migrate)
        {
            string raw = File.ReadAllText(manifestPath, Encoding.UTF8);
            InstallationRecord record = InstallationRecord.ParseJson(raw);
            if (!String.Equals(record.GameDirectory, root, StringComparison.Ordinal) ||
                !Hex64Regex.IsMatch(record.InstalledHash) ||
                (!String.IsNullOrEmpty(record.PreviousHash) && !Hex64Regex.IsMatch(record.PreviousHash)) ||
                !record.HasScriptChanged)
            {
                throw new InvalidOperationException("Invalid LfsPad installation record.");
            }
            string backup = Path.GetFullPath(record.BackupDirectory);
            string backupParent = Path.Combine(root, @"addons\LfsPad\backups");
            if (!String.Equals(Path.GetDirectoryName(backup), backupParent, StringComparison.Ordinal))
                throw new InvalidOperationException("Unexpected backup location.");
            AssertSafePath(backup, true);
            if (!Directory.Exists(backup))
                throw new InvalidOperationException("Installation backup directory is missing.");
            record.BackupDirectory = backup;
            if (String.Equals(record.Loader, "dxgi", StringComparison.Ordinal))
            {
                string dxgiPath = Path.Combine(root, "dxgi.dll");
                string currentHash = File.Exists(dxgiPath) ? Sha256Hex(dxgiPath) : "";
                if (!String.Equals(currentHash, record.InstalledHash, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException("Installed LfsPad does not match the installation record.");
                return new LoadedInstallation { Record = record, CurrentHash = currentHash, Legacy = false };
            }
            if (record.HasLoader)
                throw new InvalidOperationException("Unknown LfsPad loader in installation record.");
            string directInput = Path.Combine(root, "dinput8.dll");
            string previous = Path.Combine(root, "LfsPad.previous.dll");
            AssertSafePath(directInput, false);
            AssertSafePath(previous, false);
            string previousHash = File.Exists(previous) ? Sha256Hex(previous) : "";
            if (!String.Equals(previousHash, record.PreviousHash, StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("The chained DLL changed.");
            if (!String.IsNullOrEmpty(record.PreviousHash))
            {
                string original = Path.Combine(backup, "dinput8.dll");
                AssertSafePath(original, false);
                if (!String.Equals(Sha256Hex(original), record.PreviousHash, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException("The backed-up DLL changed.");
            }
            string currentDiHash = File.Exists(directInput) ? Sha256Hex(directInput) : "";
            if (!String.Equals(currentDiHash, record.InstalledHash, StringComparison.OrdinalIgnoreCase) &&
                !String.Equals(currentDiHash, previousHash, StringComparison.OrdinalIgnoreCase))
            {
                string productName = "";
                try { productName = FileVersionInfo.GetVersionInfo(directInput).ProductName ?? ""; }
                catch { }
                if (!migrate || (!String.IsNullOrEmpty(currentDiHash) &&
                    !String.Equals(productName, "RFS - Live for Speed role-play mod", StringComparison.Ordinal)))
                {
                    throw new InvalidOperationException("Installed LfsPad does not match the installation record.");
                }
                if (!String.IsNullOrEmpty(currentDiHash))
                    AssertWin32Dll(directInput);
            }
            return new LoadedInstallation { Record = record, CurrentHash = currentDiHash, Legacy = true };
        }

        private static bool IsLikelyLfsPadOrEmpty(string root, string dxgiPath, string manifestPath)
        {
            if (!File.Exists(dxgiPath))
                return true;
            if (File.Exists(manifestPath) || Directory.Exists(Path.Combine(root, @"addons\LfsPad\backups")))
                return true;
            try
            {
                string prod = FileVersionInfo.GetVersionInfo(dxgiPath).ProductName ?? "";
                if (prod.IndexOf("LfsPad", StringComparison.OrdinalIgnoreCase) >= 0)
                    return true;
            }
            catch { }
            return false;
        }

        public static InstallResult InstallOrUpdate(string gameDirectory, PayloadProvider payload,
            bool english, bool repairMode)
        {
            if (payload == null)
                throw new ArgumentNullException("payload");
            string root = Path.GetFullPath(gameDirectory).TrimEnd('\\');
            using (OpenInstallationLock(root, english))
            {
                string exePath = Path.Combine(root, "LFS.exe");
                if (!File.Exists(exePath))
                    throw new InvalidOperationException(Msg(english, "Seçilen klasörde LFS.exe bulunamadı.", "LFS.exe was not found."));
                string buildVersion = DetectGameBuild(root);
                if (buildVersion == null)
                {
                    throw new InvalidOperationException(Msg(english,
                        "Bu klasörde doğrulanmamış bir LFS sürümü var. Desteklenen (" + SupportedBuilds.Summary + ") bir LFS sürümü seç.",
                        "Only verified LFS builds (" + SupportedBuilds.Summary + ") are supported."));
                }

                byte[] dllBytes = payload.ReadBytes("dxgi.dll");
                byte[] iniBytes = payload.ReadBytes("LfsPad.ini");
                string stagingTemp = Path.Combine(Path.GetTempPath(), "LfsPadVerify-" + Guid.NewGuid().ToString("N"));
                string tempDll = Path.Combine(stagingTemp, "dxgi.dll");
                string newHash;
                Directory.CreateDirectory(stagingTemp);
                try
                {
                    File.WriteAllBytes(tempDll, dllBytes);
                    AssertWin32Dll(tempDll);
                    newHash = Sha256Hex(tempDll);
                }
                finally
                {
                    try
                    {
                        if (File.Exists(tempDll)) File.Delete(tempDll);
                        if (Directory.Exists(stagingTemp)) Directory.Delete(stagingTemp);
                    }
                    catch { }
                }

                const string manifestRel = @"addons\LfsPad\installation.json";
                const string autoexecRel = @"data\script\autoexec.lfs";
                string manifestPath = Path.Combine(root, manifestRel);
                string autoexecPath = Path.Combine(root, autoexecRel);
                string dxgiDest = Path.Combine(root, "dxgi.dll");
                bool update = File.Exists(manifestPath);

                var changes = new List<KeyValuePair<string, string>>();
                LoadedInstallation existing = null;
                InstallationRecord old = null;
                bool newLoader = true;
                bool scriptChanged = false;
                int port = 29999;
                GameText scriptFile = null;

                if (update && !repairMode)
                {
                    existing = ReadInstallation(root, manifestPath, true);
                    old = existing.Record;
                    newLoader = existing.Legacy;
                    scriptFile = ReadGameText(autoexecPath);
                    if (GetStartupInSimPort(scriptFile.Text, english) == null)
                    {
                        port = GetLfsPadGeneralInt(root, "InSimPort", 29999);
                        if (port < 1 || port > 65535) port = 29999;
                        scriptChanged = true;
                    }
                }
                else if (update && repairMode)
                {
                    try
                    {
                        existing = ReadInstallation(root, manifestPath, true);
                        old = existing.Record;
                        newLoader = existing.Legacy;
                    }
                    catch
                    {
                        existing = null;
                        old = null;
                        newLoader = !File.Exists(dxgiDest);
                        if (!IsLikelyLfsPadOrEmpty(root, dxgiDest, manifestPath))
                        {
                            throw new InvalidOperationException(Msg(english,
                                "Oyun klasöründe başka bir moda ait dxgi.dll var. Kurulum bu dosyayı değiştirmedi.",
                                "Another dxgi.dll is already installed in the game folder."));
                        }
                    }
                    scriptFile = ReadGameText(autoexecPath);
                    if (GetStartupInSimPort(scriptFile.Text, english) == null)
                    {
                        port = File.Exists(Path.Combine(root, "LfsPad.ini"))
                            ? GetLfsPadGeneralInt(root, "InSimPort", 29999)
                            : 29999;
                        if (port < 1 || port > 65535) port = 29999;
                        scriptChanged = true;
                    }
                }
                else
                {
                    if (File.Exists(Path.Combine(root, "LfsPad.previous.dll")) && !repairMode)
                        throw new InvalidOperationException("LfsPad.previous.dll exists without an installation record.");
                    newLoader = !File.Exists(dxgiDest);
                    if (File.Exists(dxgiDest) && (!repairMode || !IsLikelyLfsPadOrEmpty(root, dxgiDest, manifestPath)))
                    {
                        throw new InvalidOperationException(Msg(english,
                            "Oyun klasöründe başka bir moda ait dxgi.dll var. Kurulum bu dosyayı değiştirmedi.",
                            "Another dxgi.dll is already installed in the game folder."));
                    }
                    scriptFile = ReadGameText(autoexecPath);
                    int? foundPort = GetStartupInSimPort(scriptFile.Text, english);
                    scriptChanged = foundPort == null;
                    port = foundPort.HasValue ? foundPort.Value : 29999;
                }

                if (newLoader && File.Exists(dxgiDest))
                {
                    throw new InvalidOperationException(Msg(english,
                        "Oyun klasöründe başka bir moda ait dxgi.dll var. Kurulum bu dosyayı değiştirmedi.",
                        "Another dxgi.dll is already installed in the game folder."));
                }

                string cfgPath = Path.Combine(root, "cfg.txt");
                GameText cfgFile = null;
                string cfgUpdated = null;
                bool outSimChanged = false;
                if (File.Exists(cfgPath))
                {
                    cfgFile = ReadGameText(cfgPath);
                    cfgUpdated = EnableDefaultOutSim(cfgFile.Text);
                    outSimChanged = !String.Equals(cfgUpdated, cfgFile.Text, StringComparison.Ordinal);
                }

                if (update && !repairMode && existing != null && !newLoader && !scriptChanged && !outSimChanged &&
                    String.Equals(newHash, existing.CurrentHash, StringComparison.OrdinalIgnoreCase))
                {
                    string workerBackup = NewBackupFolder(root, "worker-");
                    AddUpdateWorkerChanges(root, payload, workerBackup, changes);
                    if (changes.Count > 0)
                        SetInstallationFiles(root, workerBackup, changes, false);
                    RemoveOldBackups(root, old.BackupDirectory, 3);
                    return new InstallResult
                    {
                        Outcome = InstallOutcome.AlreadyInstalled,
                        BackupDirectory = workerBackup,
                        BuildVersion = buildVersion,
                        Message = Msg(english, "Bu LfsPad sürümü zaten kurulu.", "This version is already installed.")
                    };
                }

                string prefix = repairMode ? "repair-" : (update ? "update-" : "");
                string backup = NewBackupFolder(root, prefix);
                string stagedDll = Path.Combine(backup, "dxgi.new");
                File.WriteAllBytes(stagedDll, dllBytes);
                if (!String.Equals(Sha256Hex(stagedDll), newHash, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException("Install copy verification failed.");

                if (update && existing != null && existing.Legacy && old != null)
                {
                    if (String.Equals(existing.CurrentHash, old.InstalledHash, StringComparison.OrdinalIgnoreCase))
                    {
                        if (!String.IsNullOrEmpty(old.PreviousHash))
                        {
                            string restore = Path.Combine(backup, "dinput8.original");
                            File.Copy(Path.Combine(old.BackupDirectory, "dinput8.dll"), restore, true);
                            if (!String.Equals(Sha256Hex(restore), old.PreviousHash, StringComparison.OrdinalIgnoreCase))
                                throw new InvalidOperationException("Original DLL copy verification failed.");
                            changes.Add(new KeyValuePair<string, string>("dinput8.dll", restore));
                        }
                        else
                        {
                            changes.Add(new KeyValuePair<string, string>("dinput8.dll", null));
                        }
                    }
                    if (!String.IsNullOrEmpty(old.PreviousHash))
                        changes.Add(new KeyValuePair<string, string>("LfsPad.previous.dll", null));
                }
                changes.Add(new KeyValuePair<string, string>("dxgi.dll", stagedDll));

                string iniPath = Path.Combine(root, "LfsPad.ini");
                bool hasIni = File.Exists(iniPath);
                if (!update || repairMode)
                {
                    Encoding latin1 = Encoding.GetEncoding(28591);
                    GameText iniFile;
                    if (hasIni)
                    {
                        iniFile = ReadGameText(iniPath);
                    }
                    else
                    {
                        string text = latin1.GetString(iniBytes);
                        if (english)
                            text = text.Replace("Language=tr", "Language=en");
                        iniFile = new GameText { Text = text, Encoding = latin1 };
                    }
                    string updatedIni = SetLfsPadInSimPort(iniFile.Text, port);
                    if (!hasIni || !String.Equals(updatedIni, iniFile.Text, StringComparison.Ordinal))
                    {
                        string stagedIni = Path.Combine(backup, "ini.new");
                        File.WriteAllBytes(stagedIni, iniFile.Encoding.GetBytes(updatedIni));
                        changes.Add(new KeyValuePair<string, string>("LfsPad.ini", stagedIni));
                    }
                }

                if (scriptChanged)
                {
                    string cmd = "\r\n// LfsPad state connection\r\n/insim " +
                        port.ToString(CultureInfo.InvariantCulture) + "\r\n";
                    string autoexecDir = Path.GetDirectoryName(autoexecPath);
                    if (!String.IsNullOrEmpty(autoexecDir))
                        Directory.CreateDirectory(autoexecDir);
                    string stagedScript = Path.Combine(backup, "script.new");
                    File.WriteAllBytes(stagedScript, scriptFile.Encoding.GetBytes(scriptFile.Text + cmd));
                    changes.Add(new KeyValuePair<string, string>(autoexecRel, stagedScript));
                }

                if (outSimChanged)
                {
                    string stagedCfg = Path.Combine(backup, "cfg.new");
                    File.WriteAllBytes(stagedCfg, cfgFile.Encoding.GetBytes(cfgUpdated));
                    changes.Add(new KeyValuePair<string, string>("cfg.txt", stagedCfg));
                }

                string preservedBackup = (old != null && Directory.Exists(old.BackupDirectory))
                    ? old.BackupDirectory : backup;
                var nextManifest = new InstallationRecord
                {
                    GameDirectory = root,
                    BackupDirectory = preservedBackup,
                    ScriptChanged = scriptChanged || (old != null && old.ScriptChanged),
                    OutSimChanged = outSimChanged || (old != null && old.OutSimChanged),
                    InstalledHash = newHash,
                    PreviousHash = "",
                    Loader = "dxgi"
                };
                string stagedManifest = Path.Combine(backup, "installation.new");
                File.WriteAllText(stagedManifest, nextManifest.ToJson(), Encoding.UTF8);
                changes.Add(new KeyValuePair<string, string>(manifestRel, stagedManifest));

                AddUpdateWorkerChanges(root, payload, backup, changes);
                SetInstallationFiles(root, backup, changes, newLoader);
                if (update || repairMode)
                    RemoveOldBackups(root, nextManifest.BackupDirectory, 3);

                InstallOutcome outcome = repairMode ? InstallOutcome.Repaired
                    : (update ? InstallOutcome.Updated : InstallOutcome.Installed);
                string message = repairMode
                    ? Msg(english, "LfsPad kurulumu onarıldı. LFS’yi açabilirsin.", "LfsPad installation repaired. You can start LFS.")
                    : (update
                        ? Msg(english, "LfsPad başarıyla güncellendi. LFS’yi açabilirsin.", "LfsPad has been updated. You can start LFS.")
                        : Msg(english, "LfsPad başarıyla kuruldu. LFS’yi açabilirsin.", "LfsPad is installed. You can start LFS."));
                return new InstallResult
                {
                    Outcome = outcome,
                    BackupDirectory = backup,
                    BuildVersion = buildVersion,
                    Message = message
                };
            }
        }

        public static InstallResult Uninstall(string gameDirectory, bool english)
        {
            string root = Path.GetFullPath(gameDirectory).TrimEnd('\\');
            using (OpenInstallationLock(root, english))
            {
                const string manifestRel = @"addons\LfsPad\installation.json";
                string manifestPath = Path.Combine(root, manifestRel);
                if (!File.Exists(manifestPath))
                    throw new InvalidOperationException(Msg(english, "Aktif LfsPad kurulumu bulunamadı.", "No active LfsPad installation was found."));
                LoadedInstallation installation = ReadInstallation(root, manifestPath, false);
                InstallationRecord manifest = installation.Record;
                string backup = NewBackupFolder(root, "remove-");
                var changes = new List<KeyValuePair<string, string>>();
                if (installation.Legacy)
                {
                    if (String.Equals(installation.CurrentHash, manifest.InstalledHash, StringComparison.OrdinalIgnoreCase))
                    {
                        string restore = null;
                        if (!String.IsNullOrEmpty(manifest.PreviousHash))
                        {
                            restore = Path.Combine(backup, "dinput8.original");
                            File.Copy(Path.Combine(manifest.BackupDirectory, "dinput8.dll"), restore, true);
                            if (!String.Equals(Sha256Hex(restore), manifest.PreviousHash, StringComparison.OrdinalIgnoreCase))
                                throw new InvalidOperationException("Original DLL copy verification failed.");
                        }
                        changes.Add(new KeyValuePair<string, string>("dinput8.dll", restore));
                    }
                    if (!String.IsNullOrEmpty(manifest.PreviousHash))
                        changes.Add(new KeyValuePair<string, string>("LfsPad.previous.dll", null));
                }
                else
                {
                    changes.Add(new KeyValuePair<string, string>("dxgi.dll", null));
                }

                const string autoexecRel = @"data\script\autoexec.lfs";
                string scriptPath = Path.Combine(root, autoexecRel);
                if (manifest.ScriptChanged && File.Exists(scriptPath))
                {
                    GameText scriptFile = ReadGameText(scriptPath);
                    string clean = OwnedInSimRemovalRegex.Replace(scriptFile.Text, "");
                    if (!String.Equals(clean, scriptFile.Text, StringComparison.Ordinal))
                    {
                        string stagedClean = Path.Combine(backup, "autoexec.clean");
                        File.WriteAllBytes(stagedClean, scriptFile.Encoding.GetBytes(clean));
                        changes.Add(new KeyValuePair<string, string>(autoexecRel, stagedClean));
                    }
                }
                string cfgPath = Path.Combine(root, "cfg.txt");
                if (manifest.OutSimChanged && File.Exists(cfgPath))
                {
                    GameText cfgFile = ReadGameText(cfgPath);
                    string cleanCfg = DisableOwnedOutSim(cfgFile.Text);
                    if (!String.Equals(cleanCfg, cfgFile.Text, StringComparison.Ordinal))
                    {
                        string stagedCleanCfg = Path.Combine(backup, "cfg.clean");
                        File.WriteAllBytes(stagedCleanCfg, cfgFile.Encoding.GetBytes(cleanCfg));
                        changes.Add(new KeyValuePair<string, string>("cfg.txt", stagedCleanCfg));
                    }
                }
                changes.Add(new KeyValuePair<string, string>(manifestRel, null));
                SetInstallationFiles(root, backup, changes, false);

                string updateDir = Path.Combine(root, @"addons\LfsPad\update");
                if (Directory.Exists(updateDir))
                {
                    AssertSafePath(updateDir, true);
                    string[] files = Directory.GetFiles(updateDir);
                    for (int i = 0; i < files.Length; i++)
                    {
                        var info = new FileInfo(files[i]);
                        if ((info.Attributes & FileAttributes.ReparsePoint) != 0)
                            continue;
                        string n = info.Name;
                        if (n == "install-common.ps1" || n == "install.ps1" || n == "update.ps1" ||
                            n == "status.log" || n == "check.lock" ||
                            n.StartsWith("request-", StringComparison.OrdinalIgnoreCase))
                        {
                            AssertSafePath(info.FullName, false);
                            File.Delete(info.FullName);
                        }
                    }
                    if (Directory.GetFileSystemEntries(updateDir).Length == 0)
                        Directory.Delete(updateDir);
                }

                return new InstallResult
                {
                    Outcome = InstallOutcome.Uninstalled,
                    BackupDirectory = backup,
                    Message = Msg(english, "LfsPad oyun klasöründen kaldırıldı.", "LfsPad has been uninstalled.")
                };
            }
        }

        private static void ReplaceFileSafely(string staged, string destination, string backupPath)
        {
            if (File.Exists(destination))
                File.Replace(staged, destination, backupPath);
            else
                File.Move(staged, destination);
        }

        private static string ReadLogTail(string logPath, int maxBytes, int maxLines)
        {
            byte[] buffer;
            long startOffset;
            using (var fs = new FileStream(logPath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            {
                long length = fs.Length;
                if (length <= 0)
                    return "";
                startOffset = Math.Max(0L, length - maxBytes);
                int toRead = (int)Math.Min(length - startOffset, maxBytes);
                buffer = new byte[toRead];
                fs.Position = startOffset;
                int offset = 0;
                while (offset < toRead)
                {
                    int read = fs.Read(buffer, offset, toRead - offset);
                    if (read <= 0)
                        break;
                    offset += read;
                }
                if (offset < toRead)
                    Array.Resize(ref buffer, offset);
            }
            string text = Encoding.UTF8.GetString(buffer).Replace("\r\n", "\n").Replace('\r', '\n');
            string[] lines = text.Split('\n');
            int first = startOffset > 0 && lines.Length > 1 ? 1 : 0;
            int end = lines.Length;
            while (end > first && String.IsNullOrEmpty(lines[end - 1]))
                end--;
            int start = Math.Max(first, end - maxLines);
            var sb = new StringBuilder();
            for (int i = start; i < end; i++)
            {
                if (i > start)
                    sb.AppendLine();
                sb.Append(lines[i]);
            }
            return sb.ToString();
        }

        public static DiagnosticReport Diagnose(string gameDirectory, byte[] expectedDllBytes, bool english)
        {
            string root = String.IsNullOrWhiteSpace(gameDirectory) ? "" : Path.GetFullPath(gameDirectory.Trim()).TrimEnd('\\');
            var report = new DiagnosticReport
            {
                GameDirectory = root,
                LogPath = String.IsNullOrEmpty(root) ? "" : Path.Combine(root, "LfsPad.log")
            };
            if (String.IsNullOrEmpty(root) || !Directory.Exists(root))
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = Msg(english, "Oyun klasörü", "Game folder"),
                    Detail = Msg(english, "Klasör bulunamadı.", "Folder not found.")
                });
                return report;
            }
            try
            {
                AssertSafePath(root, true);
            }
            catch (Exception ex)
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = Msg(english, "Oyun klasörü", "Game folder"),
                    Detail = ex.Message
                });
                return report;
            }

            // 1. LFS.exe build
            string exePath = Path.Combine(root, "LFS.exe");
            bool foreignDxgi = false;
            if (!File.Exists(exePath))
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = "LFS.exe",
                    Detail = Msg(english, "LFS.exe bulunamadı.", "LFS.exe was not found.")
                });
            }
            else
            {
                try
                {
                    AssertSafePath(exePath, false);
                    report.BuildVersion = DetectGameBuild(root);
                    if (report.BuildVersion != null)
                    {
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Ok,
                            Label = "LFS.exe",
                            Detail = Msg(english, "Doğrulandı: ", "Verified: ") + report.BuildVersion
                        });
                    }
                    else
                    {
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Warning,
                            Label = "LFS.exe",
                            Detail = Msg(english,
                                "Hash tablosunda yok (sürüş/AoB uyumlu mod gerekir).",
                                "Unverified executable hash (fallback / AoB mode required).")
                        });
                    }
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Error,
                        Label = "LFS.exe",
                        Detail = ex.Message
                    });
                }
            }

            // 2. installation.json
            string manifestPath = Path.Combine(root, @"addons\LfsPad\installation.json");
            bool manifestValid = false;
            bool manifestPresent = File.Exists(manifestPath);
            if (!manifestPresent)
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Warning,
                    Label = "installation.json",
                    Detail = Msg(english, "Kurulum kaydı yok.", "Installation record missing.")
                });
            }
            else
            {
                try
                {
                    AssertSafePath(manifestPath, false);
                    ReadInstallation(root, manifestPath, false);
                    manifestValid = true;
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Ok,
                        Label = "installation.json",
                        Detail = Msg(english, "Kurulum kaydı geçerli ve bütünlüğü tam.", "Installation record valid and verified.")
                    });
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Warning,
                        Label = "installation.json",
                        Detail = Msg(english, "Uyumsuz/bozuk kayıt: ", "Mismatch or corrupt record: ") + ex.Message
                    });
                }
            }

            // 3. dxgi.dll
            string dxgiPath = Path.Combine(root, "dxgi.dll");
            bool dllHealthy = false;
            if (!File.Exists(dxgiPath))
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = "dxgi.dll",
                    Detail = Msg(english, "dxgi.dll eksik.", "dxgi.dll is missing.")
                });
            }
            else
            {
                try
                {
                    AssertSafePath(dxgiPath, false);
                    AssertWin32Dll(dxgiPath);
                    string diskHash = Sha256Hex(dxgiPath);
                    if (!IsLikelyLfsPadOrEmpty(root, dxgiPath, manifestPath))
                    {
                        foreignDxgi = true;
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Error,
                            Label = "dxgi.dll",
                            Detail = Msg(english,
                                "Başka bir moda ait dxgi.dll algılandı (üzerine yazılmayacak).",
                                "A dxgi.dll from another mod was detected (will not overwrite).")
                        });
                    }
                    else if (expectedDllBytes != null && expectedDllBytes.Length > 0)
                    {
                        string expectedHash = Sha256HexBytes(expectedDllBytes);
                        if (String.Equals(diskHash, expectedHash, StringComparison.OrdinalIgnoreCase))
                        {
                            dllHealthy = true;
                            report.Items.Add(new DiagnosticItem
                            {
                                Status = DiagnosticStatus.Ok,
                                Label = "dxgi.dll",
                                Detail = Msg(english, "Bu kurulumdaki en güncel 32-bit DLL ile eşleşiyor.", "Matches the latest 32-bit DLL in this setup.")
                            });
                        }
                        else
                        {
                            report.Items.Add(new DiagnosticItem
                            {
                                Status = DiagnosticStatus.Warning,
                                Label = "dxgi.dll",
                                Detail = Msg(english,
                                    "Farklı/eski bir LfsPad DLL sürümü kurulu (güncelleme veya onarım yapılabilir).",
                                    "Different or older LfsPad DLL installed (can update or repair).")
                            });
                        }
                    }
                    else
                    {
                        dllHealthy = true;
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Ok,
                            Label = "dxgi.dll",
                            Detail = Msg(english, "Geçerli 32-bit Windows DLL.", "Valid 32-bit Windows DLL.")
                        });
                    }
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Error,
                        Label = "dxgi.dll",
                        Detail = ex.Message
                    });
                }
            }

            // 4. autoexec.lfs & LfsPad.ini port
            string autoexecPath = Path.Combine(root, @"data\script\autoexec.lfs");
            bool inSimOk = false;
            int? scriptPort = null;
            if (!File.Exists(autoexecPath))
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Error,
                    Label = "autoexec.lfs",
                    Detail = Msg(english, "data\\script\\autoexec.lfs bulunamadı (/insim eksik).", "data\\script\\autoexec.lfs missing (/insim not set).")
                });
            }
            else
            {
                try
                {
                    AssertSafePath(autoexecPath, false);
                    scriptPort = GetStartupInSimPort(ReadGameText(autoexecPath).Text, english);
                    if (!scriptPort.HasValue)
                    {
                        report.Items.Add(new DiagnosticItem
                        {
                            Status = DiagnosticStatus.Error,
                            Label = "autoexec.lfs",
                            Detail = Msg(english, "/insim <port> komutu eksik.", "Missing /insim <port> command.")
                        });
                    }
                    else
                    {
                        int iniPort = File.Exists(Path.Combine(root, "LfsPad.ini"))
                            ? GetLfsPadGeneralInt(root, "InSimPort", 29999) : 29999;
                        if (iniPort != scriptPort.Value)
                        {
                            report.Items.Add(new DiagnosticItem
                            {
                                Status = DiagnosticStatus.Warning,
                                Label = "autoexec.lfs",
                                Detail = String.Format(CultureInfo.InvariantCulture,
                                    Msg(english, "/insim {0}, fakat LfsPad.ini InSimPort={1}.", "/insim {0}, but LfsPad.ini InSimPort={1}."),
                                    scriptPort.Value, iniPort)
                            });
                        }
                        else
                        {
                            inSimOk = true;
                            report.Items.Add(new DiagnosticItem
                            {
                                Status = DiagnosticStatus.Ok,
                                Label = "autoexec.lfs",
                                Detail = String.Format(CultureInfo.InvariantCulture, "/insim {0} <-> LfsPad.ini (OK)", scriptPort.Value)
                            });
                        }
                    }
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Error,
                        Label = "autoexec.lfs",
                        Detail = ex.Message
                    });
                }
            }

            // 5. cfg.txt OutSim check (informational)
            string cfgPath = Path.Combine(root, "cfg.txt");
            bool outSimNeedsRepair = false;
            if (File.Exists(cfgPath))
            {
                try
                {
                    AssertSafePath(cfgPath, false);
                    string cfgText = ReadGameText(cfgPath).Text;
                    outSimNeedsRepair = OutSimModeZeroRegex.IsMatch(cfgText);
                    Match modeMatch = Regex.Match(cfgText, @"(?im)^OutSim Mode[ \t]+(\d+)");
                    int outSimMode = 0;
                    if (modeMatch.Success)
                        Int32.TryParse(modeMatch.Groups[1].Value, NumberStyles.Integer, CultureInfo.InvariantCulture, out outSimMode);
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = outSimMode > 0 ? DiagnosticStatus.Ok : DiagnosticStatus.Warning,
                        Label = "cfg.txt (OutSim)",
                        Detail = outSimMode > 0
                            ? String.Format(CultureInfo.InvariantCulture, Msg(english, "Etkin (OutSim Mode {0}).", "Enabled (OutSim Mode {0})."), outSimMode)
                            : Msg(english, "Kapalı görünüyor (LFS ilk açılışta OutSim Mode kapalıysa lastik/fren titreşimi kısıtlı olur).", "Appears off (wheel slip / ABS lockup rumble requires OutSim enabled in cfg.txt).")
                    });
                }
                catch (Exception ex)
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Warning,
                        Label = "cfg.txt (OutSim)",
                        Detail = ex.Message
                    });
                }
            }

            // 6. LfsPad.log tail
            if (File.Exists(report.LogPath))
            {
                try
                {
                    AssertSafePath(report.LogPath, false);
                    var fi = new FileInfo(report.LogPath);
                    report.LogTail = ReadLogTail(report.LogPath, 65536, 8);
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Ok,
                        Label = "LfsPad.log",
                        Detail = String.Format(CultureInfo.InvariantCulture, Msg(english, "Mevcut ({0} bayt).", "Present ({0} bytes)."), fi.Length)
                    });
                }
                catch
                {
                    report.Items.Add(new DiagnosticItem
                    {
                        Status = DiagnosticStatus.Warning,
                        Label = "LfsPad.log",
                        Detail = Msg(english, "Okunamadı.", "Could not be read.")
                    });
                }
            }
            else
            {
                report.Items.Add(new DiagnosticItem
                {
                    Status = DiagnosticStatus.Warning,
                    Label = "LfsPad.log",
                    Detail = Msg(english, "Henüz oluşmamış (oyun en az bir kez açıldığında oluşur).", "Not created yet (created on first LFS launch).")
                });
            }

            report.CanRepair = report.BuildVersion != null && !foreignDxgi &&
                (!dllHealthy || !manifestValid || !inSimOk || outSimNeedsRepair || !File.Exists(Path.Combine(root, "LfsPad.ini")));
            return report;
        }

        public static string ExportConfig(string gameDirectory, string destinationFile, bool english)
        {
            string root = Path.GetFullPath(gameDirectory).TrimEnd('\\');
            AssertSafePath(root, true);
            string iniPath = Path.Combine(root, "LfsPad.ini");
            AssertSafePath(iniPath, false);
            if (!File.Exists(iniPath))
                throw new InvalidOperationException(Msg(english, "Yedeklenecek LfsPad.ini bulunamadı.", "LfsPad.ini was not found to back up."));
            var iniInfo = new FileInfo(iniPath);
            if (iniInfo.Length <= 0 || iniInfo.Length > 1048576)
                throw new InvalidOperationException(Msg(english, "LfsPad.ini boş veya geçersiz boyutta.", "LfsPad.ini is empty or too large."));
            string dest = Path.GetFullPath(destinationFile);
            AssertSafePath(dest, false);
            string parent = Path.GetDirectoryName(dest);
            if (!String.IsNullOrEmpty(parent) && !Directory.Exists(parent))
                Directory.CreateDirectory(parent);
            byte[] raw = File.ReadAllBytes(iniPath);
            string temp = dest + ".tmp-" + Guid.NewGuid().ToString("N");
            try
            {
                File.WriteAllBytes(temp, raw);
                ReplaceFileSafely(temp, dest, null);
            }
            finally
            {
                try { if (File.Exists(temp)) File.Delete(temp); }
                catch { }
            }
            return Msg(english, "Ayarlar yedeklendi: " + dest, "Configuration backed up to: " + dest);
        }

        public static string ImportConfig(string gameDirectory, string sourceFile, bool english)
        {
            string root = Path.GetFullPath(gameDirectory).TrimEnd('\\');
            using (OpenInstallationLock(root, english))
            {
                string src = Path.GetFullPath(sourceFile);
                AssertSafePath(src, false);
                if (!File.Exists(src))
                    throw new InvalidOperationException(Msg(english, "Seçilen yedek dosyası bulunamadı.", "The selected backup file was not found."));
                var srcInfo = new FileInfo(src);
                if (srcInfo.Length <= 0 || srcInfo.Length > 1048576)
                    throw new InvalidOperationException(Msg(english, "Seçilen ayar dosyası boş veya geçersiz boyutta.", "The selected configuration file is empty or too large."));
                byte[] raw = File.ReadAllBytes(src);
                if (raw.Length == 0 || raw.Length > 1048576)
                    throw new InvalidOperationException(Msg(english, "Seçilen ayar dosyası boş veya geçersiz boyutta.", "The selected configuration file is empty or too large."));
                GameText parsed = ReadGameText(src);
                if (!Regex.IsMatch(parsed.Text, @"(?im)^[ \t]*\[(General|Input)\]"))
                    throw new InvalidOperationException(Msg(english, "Dosya geçerli bir LfsPad.ini yedeği değil ([General] veya [Input] eksik).", "File is not a valid LfsPad.ini backup (missing [General] or [Input])."));
                string iniPath = Path.Combine(root, "LfsPad.ini");
                string backupPath = Path.Combine(root, "LfsPad.ini.bak");
                AssertSafePath(iniPath, false);
                AssertSafePath(backupPath, false);
                string temp = iniPath + ".tmp-" + Guid.NewGuid().ToString("N");
                try
                {
                    File.WriteAllBytes(temp, raw);
                    ReplaceFileSafely(temp, iniPath, File.Exists(iniPath) ? backupPath : null);
                }
                finally
                {
                    try { if (File.Exists(temp)) File.Delete(temp); }
                    catch { }
                }
                return Msg(english, "Ayarlar geri yüklendi (önceki dosya LfsPad.ini.bak olarak saklandı).", "Configuration restored (previous file saved as LfsPad.ini.bak).");
            }
        }
    }
}
