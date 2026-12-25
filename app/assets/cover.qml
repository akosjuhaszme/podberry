// SPDX-License-Identifier: MIT
// Active Frame: what the minimised app shows on the home screen.
// The Passport has two sizes and wants a MultiCover with one cover for each.
import bb.cascades 1.4

MultiCover {
    SceneCover {
        MultiCover.level: CoverDetailLevel.High
        content: Container {
            background: Color.create("#24304a")
            leftPadding: 20
            rightPadding: 20
            topPadding: 16
            ImageView {
                visible: _player.hasCurrent && _player.cover != ""
                imageSource: _player.cover
                scalingMethod: ScalingMethod.AspectFit
                preferredWidth: 200
                preferredHeight: 200
                horizontalAlignment: HorizontalAlignment.Center
            }
            Label {
                text: _player.hasCurrent ? _player.title : (_player.continueTitle != "" ? _player.continueTitle : "PodBerry")
                multiline: true
                textStyle.color: Color.White
                textStyle.base: SystemDefaults.TextStyles.BodyText
            }
            Label {
                visible: _player.hasCurrent
                text: (_player.playing ? "" : qsTr("Paused") + " · ") + _player.positionText + " / " + _player.durationText
                textStyle.color: Color.create("#c6d0de")
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
        }
    }
    SceneCover {
        MultiCover.level: CoverDetailLevel.Medium
        content: Container {
            background: Color.create("#24304a")
            leftPadding: 16
            rightPadding: 16
            topPadding: 8
            Label {
                text: _player.hasCurrent ? _player.title : (_player.continueTitle != "" ? _player.continueTitle : "PodBerry")
                textStyle.color: Color.White
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Label {
                visible: _player.hasCurrent
                text: (_player.playing ? "" : qsTr("Paused") + " · ") + _player.positionText + " / " + _player.durationText
                textStyle.color: Color.create("#c6d0de")
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
        }
    }
}
