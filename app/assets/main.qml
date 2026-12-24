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
            SegmentedControl {
                id: sectionControl
                property bool ready: false
                horizontalAlignment: HorizontalAlignment.Fill
                Option {
                    text: qsTr("Audiobooks")
                }
                Option {
                    text: qsTr("Podcasts")
                }
                Option {
                    text: qsTr("Music")
                }
                onSelectedIndexChanged: {
                    // Not while the page is being built: that would forget the last choice.
                    if (sectionControl.ready && sectionControl.selectedIndex >= 0)
                        _player.section = sectionControl.selectedIndex;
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
                text: _player.section == 0 ? qsTr("No audiobooks yet. Copy them to documents/PodBerry/Audiobooks on the phone, one folder for each book, then choose Rescan.")
                    : _player.section == 1 ? qsTr("No podcasts yet. Copy them to documents/PodBerry/Podcasts on the phone, then choose Rescan.")
                    : qsTr("No audio files in the music and downloads folders.")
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
        sectionControl.selectedIndex = _player.section;
        sectionControl.ready = true;
    }
}
