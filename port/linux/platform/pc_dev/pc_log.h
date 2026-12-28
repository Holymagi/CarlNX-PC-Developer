// CarlNX PC Developer: what pc_log.cpp has besides platform.h's PortSwitchDiag* functions.
#pragma once

// --log-stdout: the log's lines on stdout too. Before PortSwitchLogInit
void PortPcLogMirror(bool wanted);
// the crash report's (PortPcInstallCrashHandler): a line, and the end of it, with the last breadcrumbs
void PortPcLogCrashLine(const char *line);
void PortPcLogCrashEnd();
// stderr's last lines, then the log's end
void PortPcLogClose();
