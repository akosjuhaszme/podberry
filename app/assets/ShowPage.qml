// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: showPage
    property string feed: ""
    property string showTitle: ""
    titleBar: TitleBar {
        title: showPage.showTitle
    }
    shortcuts: [
        Shortcut { key: "r"; onTriggered: _podcasts.refresh(showPage.feed) },
        Shortcut { key: "Space"; onTriggered: if (_player.hasCurrent) _player.togglePlay() },
        Shortcut { key: "t"; onTriggered: episodeList.scrollToPosition(ScrollPosition.Beginning, ScrollAnimation.Smooth) },
        Shortcut { key: "b"; onTriggered: episodeList.scrollToPosition(ScrollPosition.End, ScrollAnimation.Smooth) }
    ]
    actions: [
        ActionItem {
            title: qsTr("Check for new episodes")
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: _podcasts.refresh(showPage.feed)
        },
        ActionItem {
            title: qsTr("Stop downloads")
            enabled: _podcasts.downloading
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: _podcasts.cancelAllDownloads()
        },
        ActionItem {
            title: qsTr("Unsubscribe")
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: {
                _podcasts.unsubscribe(showPage.feed);
                nav.pop();
            }
        }
    ]
    Container {
        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            Label {
                text: _podcasts.status
                visible: _podcasts.status != ""
                multiline: true
            }
            Label {
                text: _podcasts.downloadText
                visible: _podcasts.downloading
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SubtitleText
            }
            ActivityIndicator {
                running: _podcasts.busy
                visible: _podcasts.busy
                horizontalAlignment: HorizontalAlignment.Center
            }
        }
        ListView {
            id: episodeList
            dataModel: ArrayDataModel {
                id: episodeModel
            }
            listItemComponents: [
                ListItemComponent {
                    type: ""
                    StandardListItem {
                        id: episodeItem
                        title: ListItemData.title
                        description: ListItemData.description
                        contextActions: [
                            ActionSet {
                                title: ListItemData.title
                                ActionItem {
                                    title: qsTr("Stop download")
                                    enabled: ListItemData.state == "waiting"
                                    onTriggered: episodeItem.ListItem.view.stopDownload(ListItemData.path)
                                }
                                DeleteActionItem {
                                    title: qsTr("Delete download")
                                    enabled: ListItemData.state == "downloaded"
                                    onTriggered: episodeItem.ListItem.view.removeDownload(ListItemData.path)
                                }
                            }
                        ]
                    }
                }
            ]
            onTriggered: {
                var item = episodeModel.data(indexPath);
                if (item.state == "downloaded") {
                    _player.open(item.path);
                    nav.push(playerPageDefinition.createObject());
                } else if (item.state != "waiting") {
                    _podcasts.download(showPage.feed, item.path);
                }
            }
            function stopDownload(path) {
                _podcasts.cancelDownload(path);
            }
            function removeDownload(path) {
                _podcasts.removeDownload(path);
            }
        }
    }
    function fill() {
        var list = _podcasts.episodes(showPage.feed);
        // Same episodes: only refresh the texts, so the list keeps its scroll position.
        if (list.length == episodeModel.size()) {
            for (var i = 0; i < list.length; ++i)
                episodeModel.replace(i, list[i]);
            return;
        }
        episodeModel.clear();
        for (var j = 0; j < list.length; ++j)
            episodeModel.append(list[j]);
    }
    onCreationCompleted: _podcasts.episodesChanged.connect(showPage.fill)
}
