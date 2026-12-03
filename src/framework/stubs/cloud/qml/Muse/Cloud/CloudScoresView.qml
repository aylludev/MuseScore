import QtQuick

import Muse.Ui
import Muse.UiComponents

Rectangle {
    id: stub

    color: ui.theme.backgroundPrimaryColor

    property string searchText

    property int viewType

    property alias backgroundColor: stub.color
    property real sideMargin

    property NavigationSection navigationSection
    property int navigationOrder

    // ScoreApp spike: keep the stub's API in sync with the real CloudScoresView,
    // which ScoresPage.qml binds to.
    signal createNewScoreRequested()
    signal openScoreRequested(var scorePath, var displayName)
    signal revealInFileBrowserRequested(var scorePath)
    signal viewOnlineRequested(var scoreId)
    signal deleteScoreRequested(var scoreId, var scoreName)

    function refresh() {}

    StyledTextLabel {
        anchors.centerIn: parent
        text: "CloudScoresView Stub"
    }
}
