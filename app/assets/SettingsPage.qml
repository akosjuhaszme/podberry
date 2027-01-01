// SPDX-License-Identifier: MIT
import bb.cascades 1.4
import bb.cascades.pickers 1.0

Page {
    id: settingsPage
    titleBar: TitleBar {
        title: qsTr("Settings")
    }
    ScrollView {
        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            bottomPadding: ui.du(2)
            Header {
                title: qsTr("Episode downloads")
            }
            DropDown {
                id: autoDrop
                title: qsTr("Download by itself")
                Option {
                    text: qsTr("Off")
                    value: 0
                }
                Option {
                    text: qsTr("The newest episode")
                    value: 1
                }
                Option {
                    text: qsTr("The 2 newest episodes")
                    value: 2
                }
                Option {
                    text: qsTr("The 3 newest episodes")
                    value: 3
                }
                Option {
                    text: qsTr("The 5 newest episodes")
                    value: 5
                }
                Option {
                    text: qsTr("The 10 newest episodes")
                    value: 10
                }
                onSelectedIndexChanged: {
                    // Also called when the page shows the current choice: nothing to do then.
                    if (autoDrop.selectedIndex >= 0 && autoDrop.selectedValue != _podcasts.autoCount)
                        _podcasts.autoCount = autoDrop.selectedValue;
                }
            }
            Label {
                text: qsTr("Counts for every podcast you subscribe to, while PodBerry is open or minimised. An episode that you delete does not come back.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Container {
                layout: DockLayout { }
                horizontalAlignment: HorizontalAlignment.Fill
                topMargin: ui.du(2)
                Label {
                    text: qsTr("Download over mobile data")
                    verticalAlignment: VerticalAlignment.Center
                }
                ToggleButton {
                    id: mobileToggle
                    horizontalAlignment: HorizontalAlignment.Right
                    onCheckedChanged: _podcasts.mobileData = mobileToggle.checked
                }
            }
            Label {
                text: qsTr("When off, episodes wait for Wi-Fi.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            DropDown {
                id: storageDrop
                topMargin: ui.du(2)
                title: qsTr("Space for episodes")
                Option {
                    text: qsTr("No limit")
                    value: 0
                }
                Option {
                    text: "0.5 GB"
                    value: 512
                }
                Option {
                    text: "1 GB"
                    value: 1024
                }
                Option {
                    text: "2 GB"
                    value: 2048
                }
                Option {
                    text: "4 GB"
                    value: 4096
                }
                Option {
                    text: "8 GB"
                    value: 8192
                }
                Option {
                    text: "16 GB"
                    value: 16384
                }
                onSelectedIndexChanged: {
                    if (storageDrop.selectedIndex >= 0 && storageDrop.selectedValue != _podcasts.maxStorage)
                        _podcasts.maxStorage = storageDrop.selectedValue;
                }
            }
            Label {
                id: usedLabel
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Header {
                title: qsTr("Subscriptions")
                topMargin: ui.du(3)
            }
            Button {
                text: qsTr("Save to a file")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: fileLabel.text = _podcasts.saveSubscriptions()
            }
            Button {
                text: qsTr("Add from a file")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: filePicker.open()
            }
            Label {
                id: fileLabel
                text: qsTr("An OPML file, other podcast apps can read and write it too. Adding never removes a podcast.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Header {
                title: qsTr("New episodes")
                topMargin: ui.du(3)
            }
            DropDown {
                title: qsTr("Check in the background")
                selectedIndex: _background.minutes == 0 ? 0 : (_background.minutes == 180 ? 2 : 1)
                onSelectedValueChanged: _background.minutes = selectedValue
                Option {
                    text: qsTr("Off")
                    value: 0
                }
                Option {
                    text: qsTr("Every 6 hours")
                    value: 360
                }
                Option {
                    text: qsTr("Every 3 hours")
                    value: 180
                }
            }
            Label {
                text: qsTr("New episodes of your podcasts appear in the Hub, also while the app is closed. The check itself downloads no episodes. It also uses mobile data, up to 256 KB for each podcast.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Label {
                text: _background.lastCheck
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Button {
                text: qsTr("Send a test notification")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: _background.tryNow()
            }
            Header {
                title: qsTr("Help with problems")
                topMargin: ui.du(3)
            }
            Button {
                text: qsTr("Log")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: nav.push(logPageDefinition.createObject())
            }
        }
    }
    function choose(drop, value) {
        for (var i = 0; i < drop.count(); ++i)
            if (drop.at(i).value == value && drop.selectedIndex != i)
                drop.selectedIndex = i;
    }
    attachedObjects: [
        FilePicker {
            id: filePicker
            type: FileType.Other
            mode: FilePickerMode.Picker
            title: qsTr("Choose an OPML file")
            directories: ["/accounts/1000/shared/documents/PodBerry", "/accounts/1000/shared/downloads"]
            onFileSelected: fileLabel.text = _podcasts.addSubscriptions(selectedFiles[0])
        }
    ]
    onCreationCompleted: {
        _background.reload();
        settingsPage.choose(autoDrop, _podcasts.autoCount);
        settingsPage.choose(storageDrop, _podcasts.maxStorage);
        mobileToggle.checked = _podcasts.mobileData;
        usedLabel.text = qsTr("In use now: %1. When the space is full, the oldest episodes that you finished are deleted. Others are never deleted by themselves.").arg(_podcasts.usedText());
    }
}
