#include "LiveKitSession.h"

#ifdef MEET_WITH_LIVEKIT
#include <livekit/core/livekit_client.h>
#endif

LiveKitSession::LiveKitSession(QObject* parent) : QObject(parent) {}

QString LiveKitSession::sdkVersion() const {
#ifdef MEET_WITH_LIVEKIT
    return QString::fromStdString(livekit::core::Version());
#else
    return {};
#endif
}

void LiveKitSession::join(const QString& url, const QString& token) {
    Q_UNUSED(url);
    Q_UNUSED(token);
    emit errorOccurred(tr("Room connection is not implemented yet. Use Preview to explore the UI."));
}
