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
    shortcuts: [
        Shortcut { key: "Space"; onTriggered: _player.togglePlay() },
        Shortcut { key: "n"; onTriggered: _player.nextFile() },
        Shortcut { key: "p"; onTriggered: _player.previousFile() },
        Shortcut { key: "f"; onTriggered: _player.skip(30000) },
        Shortcut { key: "r"; onTriggered: _player.skip(-30000) }
    ]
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
        topPadding: ui.du(3)
        ImageView {
            visible: _player.cover != ""
            imageSource: _player.cover
            scalingMethod: ScalingMethod.AspectFit
            preferredWidth: ui.du(26)
            preferredHeight: ui.du(26)
            horizontalAlignment: HorizontalAlignment.Center
        }
        Label {
            text: _player.title
            multiline: true
            horizontalAlignment: HorizontalAlignment.Fill
            textStyle.base: SystemDefaults.TextStyles.BigText
            textStyle.textAlign: TextAlign.Center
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
                verticalAlignment: VerticalAlignment.Center
            }
            Container {
                visible: _player.canShuffle // never for audiobooks
                layout: StackLayout {
                    orientation: LayoutOrientation.LeftToRight
                }
                horizontalAlignment: HorizontalAlignment.Center
                verticalAlignment: VerticalAlignment.Center
                Label {
                    text: qsTr("Shuffle")
                    verticalAlignment: VerticalAlignment.Center
                }
                ToggleButton {
                    id: shuffleToggle
                    verticalAlignment: VerticalAlignment.Center
                    onCheckedChanged: {
                        // Also called when the page shows the current state: nothing to do then.
                        if (shuffleToggle.checked != _player.shuffle)
                            _player.shuffle = shuffleToggle.checked;
                    }
                }
            }
            Label {
                text: _player.durationText
                horizontalAlignment: HorizontalAlignment.Right
                verticalAlignment: VerticalAlignment.Center
            }
        }
        Container {
            topMargin: ui.du(3)
            DropDown {
                id: speedDrop
                title: qsTr("Speed")
                Option {
                    text: "0.8×"
                    value: 80
                }
                Option {
                    text: "1×"
                    value: 100
                }
                Option {
                    text: "1.25×"
                    value: 125
                }
                Option {
                    text: "1.5×"
                    value: 150
                }
                Option {
                    text: "1.75×"
                    value: 175
                }
                Option {
                    text: "2×"
                    value: 200
                }
                onSelectedIndexChanged: {
                    // Also called when the page shows the current choice: nothing to do then.
                    if (speedDrop.selectedIndex >= 0 && speedDrop.selectedValue != _player.speedPercent)
                        _player.speedPercent = speedDrop.selectedValue;
                }
            }
            DropDown {
                id: sleepDrop
                title: qsTr("Sleep timer")
                Option {
                    text: qsTr("Off")
                    value: 0
                }
                Option {
                    text: qsTr("15 minutes")
                    value: 15
                }
                Option {
                    text: qsTr("30 minutes")
                    value: 30
                }
                Option {
                    text: qsTr("45 minutes")
                    value: 45
                }
                Option {
                    text: qsTr("60 minutes")
                    value: 60
                }
                Option {
                    text: qsTr("End of the file")
                    value: -1
                }
                onSelectedIndexChanged: {
                    // Also called when the page shows the current choice: nothing to do then.
                    if (sleepDrop.selectedIndex >= 0 && sleepDrop.selectedValue != _player.sleepChoice)
                        _player.sleepChoice = sleepDrop.selectedValue;
                }
            }
            Label {
                text: _player.sleepText
                visible: _player.sleepText != ""
            }
        }
    }
    function choose(drop, value) {
        for (var i = 0; i < drop.count(); ++i)
            if (drop.at(i).value == value && drop.selectedIndex != i)
                drop.selectedIndex = i;
    }
    function showSpeed() {
        playerPage.choose(speedDrop, _player.speedPercent);
    }
    function showSleep() {
        playerPage.choose(sleepDrop, _player.sleepChoice);
    }
    function showShuffle() {
        shuffleToggle.checked = _player.shuffle;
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
        _player.speedChanged.connect(playerPage.showSpeed);
        _player.sleepChanged.connect(playerPage.showSleep);
        _player.shuffleChanged.connect(playerPage.showShuffle);
        playerPage.showSpeed();
        playerPage.showSleep();
        playerPage.showShuffle();
    }
}
