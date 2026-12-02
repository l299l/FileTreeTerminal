#ifndef KONSOLEPRIVATE_EXPORT_H
#define KONSOLEPRIVATE_EXPORT_H
#define KONSOLEPRIVATE_EXPORT __attribute__((visibility("default")))
#define KONSOLEPRIVATE_NO_EXPORT __attribute__((visibility("hidden")))
#define KONSOLEPRIVATE_DEPRECATED __attribute__((__deprecated__))
#define KONSOLEPRIVATE_DEPRECATED_EXPORT KONSOLEPRIVATE_EXPORT KONSOLEPRIVATE_DEPRECATED
#endif
