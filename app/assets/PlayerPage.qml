// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: playerPage
    // Only a finger on the slider may seek: its value also changes when the page
    // opens and while the file plays.
    property bool fingerOnSlider: false
    property int updatesSinceRelease: 0
    titleBar: TitleBar {
        title: _player.folderName
    }
    actions: [
        ActionItem {
            title: _player.playing ? qsTr("Pause") : qsTr("Play")
            imageSource: _player.playing ? "asset:///images/ic_pause.png" : "asset:///images/ic_play.png"
            ActionBar.placement: ActionBarPlacement.Signature
            onTriggered: _player.togglePlay()
        },
        ActionItem {
            title: qsTr("Back 30 s")
            imageSource: "asset:///images/ic_back.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: _player.skip(-30000)
        },
        ActionItem {
            title: qsTr("Forward 30 s")
            imageSource: "asset:///images/ic_forward.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: _player.skip(30000)
        },
        ActionItem {
            title: qsTr("Previous file")
            imageSource: "asset:///images/ic_prev.png"
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: _player.previousFile()
        },
        ActionItem {
            title: qsTr("Next file")
            imageSource: "asset:///images/ic_next.png"
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: _player.nextFile()
        }
    ]
    Container {
        leftPadding: ui.du(3)
        rightPadding: ui.du(3)
        topPadding: ui.du(5)
        Label {
            text: _player.title
            multiline: true
            textStyle.base: SystemDefaults.TextStyles.BigText
        }
        Label {
            text: _player.status
            visible: _player.status != ""
            multiline: true
        }
        Slider {
            id: seekSlider
            fromValue: 0
            toValue: 1
            enabled: _player.duration > 0
            horizontalAlignment: HorizontalAlignment.Fill
            onTouch: playerPage.sliderTouched(event)
            onTouchCapture: playerPage.sliderTouched(event)
            onValueChanged: {
                if (!playerPage.fingerOnSlider) return;
                playerPage.fingerOnSlider = false;
                _player.seekTo(Math.round(seekSlider.value));
            }
        }
        Container {
            layout: DockLayout { }
            horizontalAlignment: HorizontalAlignment.Fill
            Label {
                text: _player.positionText
                horizontalAlignment: HorizontalAlignment.Left
            }
            Label {
                text: _player.durationText
                horizontalAlignment: HorizontalAlignment.Right
            }
        }
    }
    function sliderTouched(event) {
        if (event.isDown())
            playerPage.fingerOnSlider = true;
        playerPage.updatesSinceRelease = 0;
        if (event.isUp() || event.isCancel())
            playerPage.updatesSinceRelease = 1;
    }
    function showPosition() {
        if (playerPage.fingerOnSlider) {
            // Released without a new value: follow the player again after a moment.
            if (playerPage.updatesSinceRelease == 0) return;
            playerPage.updatesSinceRelease = playerPage.updatesSinceRelease + 1;
            if (playerPage.updatesSinceRelease < 4) return;
            playerPage.fingerOnSlider = false;
        }
        seekSlider.toValue = _player.duration > 0 ? _player.duration : 1;
        seekSlider.value = _player.duration > 0 ? _player.position : 0;
    }
    onCreationCompleted: {
        _player.positionChanged.connect(playerPage.showPosition);
        playerPage.showPosition();
    }
}
