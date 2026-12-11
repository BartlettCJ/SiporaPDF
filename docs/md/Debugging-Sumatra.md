# Debugging SiporaPDF

## Getting logs

In the [Command Palette](Command-Palette.md), type `show log` and choose **Show Log**. SiporaPDF saves the available log and opens it in the default text editor. Review it for document paths and other private material before sharing excerpts.

## Debugging a crash or hang

With a local debugger, load symbols from the same build as the executable. For a reproducible crash, capture the failing thread’s call stack. For a hang, capture the thread stacks while the viewer is unresponsive. See [Reporting a problem](How-to-submit-bug-reports.md).

## Running as administrator

If an elevated SiporaPDF process cannot open a file sent from a regular File Explorer window, close that SiporaPDF process and start the viewer normally. Open the file again with both programs at the same privilege level.
