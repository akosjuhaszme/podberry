// SPDX-License-Identifier: MIT
import bb.cascades 1.4

// What the app is, how to use it, and what changed (Changelog.qml).
Page {
    id: aboutPage
    property variant navPane // set by main.qml
    titleBar: TitleBar {
        title: qsTr("About")
    }
    attachedObjects: [
        ComponentDefinition {
            id: feedbackPageDefinition
            source: "asset:///FeedbackPage.qml"
        },
        Invocation {
            id: kofiInvoke
            query: InvokeQuery {
                uri: "https://ko-fi.com/akosjuhaszme"
                invokeTargetId: "sys.browser"
            }
        },
        Invocation {
            id: repoInvoke
            query: InvokeQuery {
                uri: "https://github.com/akosjuhaszme/podberry"
                invokeTargetId: "sys.browser"
            }
        }
    ]
    Container {
        Container {
            horizontalAlignment: HorizontalAlignment.Fill
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(1)
            bottomPadding: ui.du(1)
            SegmentedControl {
                id: tabs
                horizontalAlignment: HorizontalAlignment.Fill
                Option {
                    text: qsTr("About")
                    selected: true
                }
                Option {
                    text: qsTr("Help")
                }
                Option {
                    text: qsTr("Changelog")
                }
                onSelectedIndexChanged: scroller.scrollToPoint(0, 0, ScrollAnimation.None)
            }
        }
        ScrollView {
            id: scroller
            horizontalAlignment: HorizontalAlignment.Fill
            layoutProperties: StackLayoutProperties {
                spaceQuota: 1
            }
            Container {
                horizontalAlignment: HorizontalAlignment.Fill
                bottomPadding: ui.du(3)

                // About
                Container {
                    visible: tabs.selectedIndex == 0
                    horizontalAlignment: HorizontalAlignment.Fill
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        topPadding: ui.du(2)
                        bottomPadding: ui.du(2)
                        ImageView {
                            imageSource: "asset:///icon.png"
                            horizontalAlignment: HorizontalAlignment.Center
                            scalingMethod: ScalingMethod.AspectFit
                            preferredWidth: ui.du(11)
                            preferredHeight: ui.du(11)
                        }
                        Label {
                            text: "PodBerry"
                            textStyle.base: SystemDefaults.TextStyles.BigText
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Label {
                            text: qsTr("Version %1").arg(_feedback.version)
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Label {
                            text: qsTr("Podcasts and audiobooks on BlackBerry 10")
                            multiline: true
                            horizontalAlignment: HorizontalAlignment.Center
                            textStyle.base: SystemDefaults.TextStyles.SubtitleText
                            textStyle.textAlign: TextAlign.Center
                        }
                    }
                    InfoSection {
                        title: qsTr("About")
                        text: qsTr("Subscribes to podcasts, downloads episodes, plays your own audiobooks and music, and remembers where you stopped in every file.")
                    }
                    InfoSection {
                        title: qsTr("Your data")
                        text: qsTr("No account. The search words go to Apple's public podcast directory, and feeds and episodes come straight from their publishers.")
                    }
                    InfoSection {
                        title: qsTr("Licence")
                        text: qsTr("Free software under the MIT licence. Uses Mbed TLS (Apache-2.0). Podcasts and cover pictures belong to their owners.")
                    }
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        bottomPadding: ui.du(2)
                        Button {
                            text: qsTr("Bug report / feedback")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: aboutPage.navPane.push(feedbackPageDefinition.createObject())
                        }
                        Button {
                            text: qsTr("Source code on GitHub")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: repoInvoke.trigger("bb.action.OPEN")
                        }
                    }
                    InfoSection {
                        title: qsTr("Support the project")
                        text: qsTr("If PodBerry is useful to you, you can support its development on Ko-fi. Scan the code with another phone or open the link.")
                    }
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        // White edge, so that other phones can read the code in the dark theme too.
                        Container {
                            horizontalAlignment: HorizontalAlignment.Center
                            background: Color.White
                            leftPadding: ui.du(1)
                            rightPadding: ui.du(1)
                            topPadding: ui.du(1)
                            bottomPadding: ui.du(1)
                            ImageView {
                                imageSource: "asset:///images/kofi_qr.png"
                                scalingMethod: ScalingMethod.AspectFit
                                preferredWidth: 370
                                preferredHeight: 370
                            }
                        }
                        Label {
                            text: "ko-fi.com/akosjuhaszme"
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Button {
                            text: qsTr("Open Ko-fi")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: kofiInvoke.trigger("bb.action.OPEN")
                        }
                    }
                }

                // Help
                Container {
                    visible: tabs.selectedIndex == 1
                    horizontalAlignment: HorizontalAlignment.Fill
                    InfoSection {
                        title: qsTr("Podcasts")
                        text: qsTr("Find podcasts: search, or enter the address of a feed.") + "\n" +
                          qsTr("Tap an episode to download it, tap it again to play it.") + "\n" +
                          qsTr("Settings: automatic downloads, mobile data, space for episodes and notifications.") + "\n" +
                          qsTr("Settings > Subscriptions: save your podcasts to an OPML file, or add the podcasts of such a file, also from another app.")
                    }
                    InfoSection {
                        title: qsTr("Audiobooks and music")
                        text: qsTr("Share audio files from the File Manager and choose PodBerry. They are copied to documents/PodBerry/Audiobooks.") + "\n" +
                          qsTr("Or copy them there yourself, one folder for each book.") + "\n" +
                          qsTr("Music comes from the music and downloads folders.") + "\n" +
                          qsTr("Hold a file to start it from the beginning or mark it as finished.")
                    }
                    InfoSection {
                        title: qsTr("Keys in the player")
                        text: qsTr("Space: play or pause") + "\n" +
                          qsTr("N / P: next / previous file") + "\n" +
                          qsTr("F / R: forward / back 30 seconds")
                    }
                    InfoSection {
                        title: qsTr("Keys in the library")
                        text: qsTr("Space: play or pause") + "\n" +
                          qsTr("S: find podcasts") + "\n" +
                          qsTr("R: check for new episodes") + "\n" +
                          qsTr("C: continue listening") + "\n" +
                          qsTr("T / B: top / bottom of the list") + "\n" +
                          qsTr("The keys do not work while you are typing in a field.")
                    }
                }

                // Changelog
                Changelog {
                    visible: tabs.selectedIndex == 2
                }
            }
        }
    }
}
