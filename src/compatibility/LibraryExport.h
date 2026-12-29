#ifndef FLUENTQT_LIBRARYEXPORT_H
#define FLUENTQT_LIBRARYEXPORT_H

#include <QtCore/qglobal.h>

// CMake defines <target>_EXPORTS privately for each shared library. A plugin
// imports the core and its dependencies while exporting its own metaobjects.
// Static consumers and standalone header probes need no DLL attributes.
#if defined(FLUENT_QT_SHARED)
#define FLUENT_QT_IMPORT Q_DECL_IMPORT
#else
#define FLUENT_QT_IMPORT
#endif

#if defined(FluentQt_EXPORTS)
#define FLUENT_QT_EXPORT Q_DECL_EXPORT
#else
#define FLUENT_QT_EXPORT FLUENT_QT_IMPORT
#endif

#if defined(FluentQtPlugins_EXPORTS)
#define FLUENT_QT_PLUGINS_EXPORT Q_DECL_EXPORT
#else
#define FLUENT_QT_PLUGINS_EXPORT FLUENT_QT_IMPORT
#endif

#if defined(FluentQtParticles_EXPORTS)
#define FLUENT_QT_PARTICLES_EXPORT Q_DECL_EXPORT
#else
#define FLUENT_QT_PARTICLES_EXPORT FLUENT_QT_IMPORT
#endif

#if defined(FluentQtChartTools_EXPORTS)
#define FLUENT_QT_CHART_TOOLS_EXPORT Q_DECL_EXPORT
#else
#define FLUENT_QT_CHART_TOOLS_EXPORT FLUENT_QT_IMPORT
#endif

#if defined(FluentQtSpatial_EXPORTS)
#define FLUENT_QT_SPATIAL_EXPORT Q_DECL_EXPORT
#else
#define FLUENT_QT_SPATIAL_EXPORT FLUENT_QT_IMPORT
#endif

#if defined(FluentQtQmlBridge_EXPORTS)
#define FLUENT_QT_QML_BRIDGE_EXPORT Q_DECL_EXPORT
#else
#define FLUENT_QT_QML_BRIDGE_EXPORT FLUENT_QT_IMPORT
#endif

#if defined(FluentQtWebBridge_EXPORTS)
#define FLUENT_QT_WEB_BRIDGE_EXPORT Q_DECL_EXPORT
#else
#define FLUENT_QT_WEB_BRIDGE_EXPORT FLUENT_QT_IMPORT
#endif

#endif // FLUENTQT_LIBRARYEXPORT_H
