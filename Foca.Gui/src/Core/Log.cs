using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;

using Foca.Core;

namespace Foca.Core;

public static class Log
{
    private static readonly object _lock = new();

    private static readonly string LogDirectory = Paths.GetLogDirectory();

    private static readonly string LogFile = Paths.GetLogFile();

    // One older file is kept, so logs use at most about twice this much space.
    private const long MaxLogFileBytes = 1024 * 1024;

    private static readonly string OldLogFile = Path.ChangeExtension(LogFile, ".1.log");

    public static void Trace(string message)
        => Write("trace", message);
    
    public static void Debug(string message)
        => Write("debug", message);

    public static void Info(string message)
        => Write("info", message);

    public static void Warning(string message)
        => Write("warn", message);

    public static void Error(string message, Exception? exception = null)
        => Write("error", exception == null
            ? message
            : $"{message}: {exception}");

    public static void Critical(string message, Exception? exception = null)
    => Write("[critical]", exception == null
        ? message
        : $"{message}: {exception}");

    private static void Write(string level, string message)
    {
        var line = $"[{DateTime.Now:yyyy-MM-dd HH\\:mm\\:ss.fff}] [GUI] [{level}] {message}";

        // See it immediately in Visual Studio's Output window
        System.Diagnostics.Debug.WriteLine(line);

        // Persist it to disk
        lock (_lock)
        {
            try
            {
                Directory.CreateDirectory(LogDirectory);
                RotateIfTooLarge();
                File.AppendAllText(
                    LogFile,
                    line + Environment.NewLine);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                // Logging must never take the app down.
                System.Diagnostics.Debug.WriteLine($"Failed to write log: {ex.Message}");
            }
        }
    }

    private static void RotateIfTooLarge()
    {
        var file = new FileInfo(LogFile);

        if (!file.Exists || file.Length < MaxLogFileBytes)
            return;

        try
        {
            File.Move(LogFile, OldLogFile, overwrite: true);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            // Another program has the file open. Keep appending and retry on the next line.
        }
    }
}