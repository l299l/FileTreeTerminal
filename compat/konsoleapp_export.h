#ifndef KONSOLEAPP_EXPORT_H
#define KONSOLEAPP_EXPORT_H
#define KONSOLEAPP_EXPORT __attribute__((visibility("default")))
#define KONSOLEAPP_NO_EXPORT __attribute__((visibility("hidden")))
#define KONSOLEAPP_DEPRECATED __attribute__((__deprecated__))
#define KONSOLEAPP_DEPRECATED_EXPORT KONSOLEAPP_EXPORT KONSOLEAPP_DEPRECATED
#endif
