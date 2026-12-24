// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: playerPage
    // The last slider value set by the player. Change signals for it can arrive
    // late, so a finger is recognised by the distance from this value.
    property real shownValue: 0
    property bool dragging: false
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
            onImmediateValueChanged: {
                if (Math.abs(seekSlider.immediateValue - playerPage.shownValue) > 2000)
                    playerPage.dragging = true;
            }
            onValueChanged: {
                if (!playerPage.dragging) return;
                playerPage.dragging = false;
                if (Math.abs(seekSlider.value - playerPage.shownValue) > 2000)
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
    function showPosition() {
        if (playerPage.dragging) return;
        playerPage.shownValue = _player.duration > 0 ? _player.position : 0;
        seekSlider.toValue = _player.duration > 0 ? _player.duration : 1;
        seekSlider.value = playerPage.shownValue;
    }
    onCreationCompleted: {
        _player.positionChanged.connect(playerPage.showPosition);
        playerPage.showPosition();
    }
}
