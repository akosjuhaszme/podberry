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
            id: showPageDefinition
            source: "asset:///ShowPage.qml"
        },
        ComponentDefinition {
            id: findPageDefinition
            source: "asset:///FindPage.qml"
        },
        ComponentDefinition {
            id: logPageDefinition
            source: "asset:///LogPage.qml"
        },
        ComponentDefinition {
            id: aboutPageDefinition
            source: "asset:///AboutPage.qml"
        },
        ComponentDefinition {
            id: settingsPageDefinition
            source: "asset:///SettingsPage.qml"
        }
    ]

    // BB10 application menu (swipe down from the top).
    Menu.definition: MenuDefinition {
        helpAction: HelpActionItem {
            title: qsTr("About")
            onTriggered: {
                var about = aboutPageDefinition.createObject();
                about.navPane = nav;
                nav.push(about);
            }
        }
        settingsAction: SettingsActionItem {
            title: qsTr("Settings")
            onTriggered: nav.push(settingsPageDefinition.createObject())
        }
    }

    Page {
        id: libraryPage
        property int itemCount: 0
        titleBar: TitleBar {
            title: "PodBerry"
        }
        // The letters of the phone's own apps. They do not fire while a text field has focus.
        shortcuts: [
            Shortcut { key: "s"; onTriggered: nav.push(findPageDefinition.createObject()) },
            Shortcut { key: "r"; onTriggered: _podcasts.refreshAll() },
            Shortcut { key: "c"; onTriggered: if (_player.continuePath != "") nav.continueListening() },
            Shortcut { key: "Space"; onTriggered: if (_player.hasCurrent) _player.togglePlay() },
            Shortcut { key: "t"; onTriggered: folderList.scrollToPosition(ScrollPosition.Beginning, ScrollAnimation.Smooth) },
            Shortcut { key: "b"; onTriggered: folderList.scrollToPosition(ScrollPosition.End, ScrollAnimation.Smooth) }
        ]
        actions: [
            ActionItem {
                title: qsTr("Find podcasts")
                imageSource: "asset:///images/ic_search_white.png"
                ActionBar.placement: ActionBarPlacement.OnBar
                onTriggered: nav.push(findPageDefinition.createObject())
            },
            ActionItem {
                title: _player.section == 1 ? qsTr("Check for new episodes") : qsTr("Rescan")
                imageSource: "asset:///images/ic_refresh.png"
                ActionBar.placement: ActionBarPlacement.InOverflow
                onTriggered: {
                    if (_player.section == 1)
                        _podcasts.refreshAll();
                    _player.rescan();
                }
            }
        ]
        Container {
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
            Container {
                visible: _player.continuePath != ""
                horizontalAlignment: HorizontalAlignment.Fill
                leftPadding: ui.du(2)
                rightPadding: ui.du(2)
                topPadding: ui.du(2)
                bottomPadding: ui.du(1)
                ImageView {
                    visible: _player.continueCover != ""
                    imageSource: _player.continueCover
                    scalingMethod: ScalingMethod.AspectFit
                    preferredWidth: ui.du(28)
                    preferredHeight: ui.du(28)
                    horizontalAlignment: HorizontalAlignment.Center
                }
                Label {
                    text: _player.continueTitle
                    multiline: true
                    autoSize.maxLineCount: 2
                    horizontalAlignment: HorizontalAlignment.Fill
                    textStyle.base: SystemDefaults.TextStyles.TitleText
                    textStyle.textAlign: TextAlign.Center
                }
                Button {
                    text: _player.playing && _player.currentPath == _player.continuePath ? qsTr("Now playing") : qsTr("Continue listening")
                    horizontalAlignment: HorizontalAlignment.Center
                    onClicked: nav.continueListening()
                }
            }
            ActivityIndicator {
                running: _player.scanning || _podcasts.busy
                visible: _player.scanning || _podcasts.busy
                horizontalAlignment: HorizontalAlignment.Center
            }
            Label {
                visible: _importer.text != ""
                text: _importer.text
                horizontalAlignment: HorizontalAlignment.Center
            }
            Label {
                visible: !_player.scanning && libraryPage.itemCount == 0
                multiline: true
                text: _player.section == 0 ? qsTr("No audiobooks yet. In the File Manager, touch and hold an audio file, then choose Share and PodBerry. You can also copy books to documents/PodBerry/Audiobooks, one folder for each book, and choose Rescan.\n\nSettings: swipe down from the top of the screen.")
                    : _player.section == 1 ? qsTr("No podcasts yet. Tap Find podcasts to look for one and subscribe.\n\nSettings for downloads: swipe down from the top of the screen.")
                    : qsTr("No audio files in the music and downloads folders.")
            }
            Label {
                visible: _player.section == 1 && _podcasts.status != ""
                text: _podcasts.status
                multiline: true
            }
            Label {
                visible: _podcasts.downloadText != ""
                text: _podcasts.downloadText
                multiline: true
                autoSize.maxLineCount: 2
                textStyle.base: SystemDefaults.TextStyles.SubtitleText
            }
            ListView {
                id: folderList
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
                    if (item.feed) {
                        nav.openShow(item.feed);
                        return;
                    }
                    var page = folderPageDefinition.createObject();
                    page.folderTitle = item.title;
                    page.folder = item.path;
                    page.fill();
                    nav.push(page);
                }
            }
        }
    }

    function continueListening() {
        _player.open(_player.continuePath);
        nav.push(playerPageDefinition.createObject());
    }

    function fillFolders() {
        // The section also changes without a tap, after subscribing to a show.
        if (sectionControl.ready && sectionControl.selectedIndex != _player.section)
            sectionControl.selectedIndex = _player.section;
        folderModel.clear();
        var shows = _player.section == 1 ? _podcasts.shows : [];
        var showFolders = {};
        for (var j = 0; j < shows.length; ++j) {
            folderModel.append(shows[j]);
            showFolders[shows[j].folder] = true;
        }
        // Folders of subscriptions are opened through the show itself.
        var list = _player.folders;
        for (var i = 0; i < list.length; ++i)
            if (!showFolders[list[i].path])
                folderModel.append(list[i]);
        libraryPage.itemCount = folderModel.size();
    }

    function openShow(feed) {
        var page = showPageDefinition.createObject();
        page.feed = feed;
        page.showTitle = _podcasts.titleOf(feed);
        page.fill();
        nav.push(page);
        _podcasts.markSeen(feed);
    }

    function showPodcasts() {
        _player.section = 1;
    }

    onPopTransitionEnded: page.destroy()

    onCreationCompleted: {
        _player.foldersChanged.connect(nav.fillFolders);
        _podcasts.showsChanged.connect(nav.fillFolders);
        _podcasts.notificationOpened.connect(nav.showPodcasts);
        nav.fillFolders();
        sectionControl.selectedIndex = _player.section;
        sectionControl.ready = true;
    }
}
