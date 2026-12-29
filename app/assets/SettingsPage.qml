// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    onCreationCompleted: _background.reload()
    titleBar: TitleBar {
        title: qsTr("Settings")
    }
    ScrollView {
        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            Header {
                title: qsTr("New episodes")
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
                text: qsTr("New episodes of your podcasts appear in the Hub, also while the app is closed. They are not downloaded by themselves. The check also uses mobile data, up to 256 KB for each podcast.")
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
        }
    }
}
