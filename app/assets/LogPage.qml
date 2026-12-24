// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    titleBar: TitleBar {
        title: qsTr("Log")
    }
    ScrollView {
        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            Label {
                text: _player.logText
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
        }
    }
}
