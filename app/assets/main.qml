// SPDX-License-Identifier: MIT
import bb.cascades 1.4

NavigationPane {
    id: nav

    attachedObjects: [
        ComponentDefinition {
            id: folderPageDefinition
            source: "asset:///FolderPage.qml"
        },
        ComponentDefinition {
            id: playerPageDefinition
            source: "asset:///PlayerPage.qml"
        },
        ComponentDefinition {
            id: logPageDefinition
            source: "asset:///LogPage.qml"
        },
        ComponentDefinition {
            id: aboutPageDefinition
            source: "asset:///AboutPage.qml"
        }
    ]

    // BB10 application menu (swipe down from the top).
    Menu.definition: MenuDefinition {
        helpAction: HelpActionItem {
            title: qsTr("About")
            onTriggered: nav.push(aboutPageDefinition.createObject())
        }
    }

    Page {
        id: libraryPage
        titleBar: TitleBar {
            title: "PodBerry"
        }
        actions: [
            ActionItem {
                title: qsTr("Rescan")
                ActionBar.placement: ActionBarPlacement.InOverflow
                onTriggered: _player.rescan()
            },
            ActionItem {
                title: qsTr("Log")
                ActionBar.placement: ActionBarPlacement.InOverflow
                onTriggered: nav.push(logPageDefinition.createObject())
            }
        ]
        Container {
            Container {
                visible: _player.hasCurrent
                leftPadding: ui.du(2)
                rightPadding: ui.du(2)
                topPadding: ui.du(2)
                bottomPadding: ui.du(1)
                Label {
                    text: _player.title
                    textStyle.base: SystemDefaults.TextStyles.TitleText
                }
                Button {
                    text: _player.playing ? qsTr("Now playing") : qsTr("Continue listening")
                    horizontalAlignment: HorizontalAlignment.Fill
                    onClicked: {
                        if (!_player.playing)
                            _player.togglePlay();
                        nav.push(playerPageDefinition.createObject());
                    }
                }
            }
            ActivityIndicator {
                running: _player.scanning
                visible: _player.scanning
                horizontalAlignment: HorizontalAlignment.Center
            }
            Label {
                visible: !_player.scanning && _player.folders.length == 0
                multiline: true
                text: qsTr("No audio files found. Copy them to the podcasts, audiobooks, music, downloads or books folder of the phone or its memory card, then choose Rescan.")
            }
            ListView {
                dataModel: ArrayDataModel {
                    id: folderModel
                }
                listItemComponents: [
                    ListItemComponent {
                        type: ""
                        StandardListItem {
                            title: ListItemData.title
                            description: ListItemData.description
                        }
                    }
                ]
                onTriggered: {
                    var item = folderModel.data(indexPath);
                    var page = folderPageDefinition.createObject();
                    page.folderTitle = item.title;
                    page.folder = item.path;
                    page.fill();
                    nav.push(page);
                }
            }
        }
    }

    function fillFolders() {
        folderModel.clear();
        var list = _player.folders;
        for (var i = 0; i < list.length; ++i)
            folderModel.append(list[i]);
    }

    onPopTransitionEnded: page.destroy()

    onCreationCompleted: {
        _player.foldersChanged.connect(nav.fillFolders);
        nav.fillFolders();
    }
}
