#include "ApplicationInfo.h"
#include "BuildVersions.h"
#ifdef MEET_WITH_LIVEKIT
#include <livekit/core/livekit_client.h>
#endif

QString ApplicationInfo::version() const { return QString::fromLatin1(meet::build::ApplicationVersion); }

QVariantList ApplicationInfo::dependencies() const {
    QVariantList result;
    const auto append = [&](const QString& name, const QString& version) {
        result.append(QVariantMap{{"name", name}, {"version", version.isEmpty() ? tr("Version not reported") : version}});
    };
    const auto runtimeQt = QString::fromLatin1(qVersion());
    append("Qt", runtimeQt == meet::build::QtVersion ? runtimeQt
        : tr("%1 (built with %2)").arg(runtimeQt, QString::fromLatin1(meet::build::QtVersion)));
#ifdef MEET_WITH_LIVEKIT
    append("LiveKit Client C++", QString::fromStdString(livekit::core::Version()));
    append("WebRTC", QString::fromLatin1(meet::build::WebRtcVersion));
    append("media-capture", QString::fromLatin1(meet::build::MediaCaptureVersion));
    append("CameraCapture", QString::fromLatin1(meet::build::CameraCaptureVersion));
    append("ScreenCaptureLite", QString::fromLatin1(meet::build::ScreenCaptureVersion));
#else
    append("LiveKit Client C++", tr("Not enabled"));
#endif
    return result;
}

QString ApplicationInfo::versionReport() const {
    QString result = name() + " " + version() + "\n";
    for (const auto& entry : dependencies()) {
        const auto dependency = entry.toMap();
        result += dependency.value("name").toString() + ": " + dependency.value("version").toString() + "\n";
    }
    return result;
}
