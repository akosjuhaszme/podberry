// SPDX-License-Identifier: MIT
import bb.cascades 1.4

// The episodes of a show. Also shows podcasts from the search that are not subscribed.
Page {
    id: showPage
    property string feed: ""
    property string showTitle: ""
    property bool subscribed: false
    property bool onlyDownloaded: false
    property bool oldestFirst: false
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
            title: qsTr("Select episodes")
            imageSource: "asset:///images/ic_select.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: episodeList.multiSelectHandler.active = true
        },
        ActionItem {
            title: showPage.oldestFirst ? qsTr("Newest first") : qsTr("Oldest first")
            imageSource: "asset:///images/ic_sort.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            onTriggered: {
                _podcasts.setOldestFirst(showPage.feed, !showPage.oldestFirst);
                episodeList.scrollToPosition(ScrollPosition.Beginning, ScrollAnimation.None);
            }
        },
        ActionItem {
            title: qsTr("Check for new episodes")
            imageSource: "asset:///images/ic_refresh.png"
            enabled: showPage.subscribed
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: _podcasts.refresh(showPage.feed)
        },
        ActionItem {
            title: qsTr("Stop downloads")
            imageSource: "asset:///images/ic_stop.png"
            enabled: _podcasts.downloadText != ""
            ActionBar.placement: ActionBarPlacement.InOverflow
            onTriggered: _podcasts.cancelAllDownloads()
        },
        ActionItem {
            title: qsTr("Unsubscribe")
            imageSource: "asset:///images/ic_unsubscribe.png"
            enabled: showPage.subscribed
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
            horizontalAlignment: HorizontalAlignment.Fill
            Button {
                visible: !showPage.subscribed
                text: qsTr("Subscribe")
                topMargin: ui.du(2)
                horizontalAlignment: HorizontalAlignment.Center
                onClicked: _podcasts.subscribe(showPage.feed)
            }
            Label {
                text: _podcasts.status
                visible: _podcasts.status != ""
                multiline: true
            }
            Label {
                text: _podcasts.downloadText
                visible: _podcasts.downloadText != ""
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SubtitleText
            }
            ActivityIndicator {
                running: _podcasts.busy
                visible: _podcasts.busy
                horizontalAlignment: HorizontalAlignment.Center
            }
        }
        SegmentedControl {
            id: filterControl
            horizontalAlignment: HorizontalAlignment.Fill
            Option {
                text: qsTr("All")
            }
            Option {
                text: qsTr("Downloaded")
            }
            onSelectedIndexChanged: {
                showPage.onlyDownloaded = filterControl.selectedIndex == 1;
                showPage.fill();
            }
        }
        Label {
            visible: showPage.onlyDownloaded && episodeList.count == 0
            text: qsTr("No downloaded episodes. Tap an episode under All to download it.")
            multiline: true
        }
        ListView {
            id: episodeList
            property int count: 0
            property int selected: 0
            dataModel: ArrayDataModel {
                id: episodeModel
            }
            multiSelectHandler {
                status: qsTr("%1 selected").arg(episodeList.selected)
                actions: [
                    ActionItem {
                        title: qsTr("Download")
                        enabled: episodeList.selected > 0
                        imageSource: "asset:///images/ic_download.png"
                        onTriggered: episodeList.forSelected("")
                    },
                    DeleteActionItem {
                        title: qsTr("Delete download")
                        enabled: episodeList.selected > 0
                        onTriggered: episodeList.forSelected("downloaded")
                    }
                ]
            }
            onSelectionChanged: episodeList.selected = episodeList.selectionList().length
            listItemComponents: [
                ListItemComponent {
                    type: ""
                    StandardListItem {
                        id: episodeItem
                        title: ListItemData.title
                        description: ListItemData.description
                        imageSource: ListItemData.state == "downloaded" ? "asset:///images/ep_downloaded.png"
                            : ListItemData.state == "waiting" ? "asset:///images/ep_waiting.png"
                            : "asset:///images/ep_server.png"
                        imageSpaceReserved: true
                        contextActions: [
                            ActionSet {
                                title: ListItemData.title
                                ActionItem {
                                    title: qsTr("Download")
                                    imageSource: "asset:///images/ic_download.png"
                                    enabled: ListItemData.state == ""
                                    onTriggered: episodeItem.ListItem.view.startDownload(ListItemData.path)
                                }
                                ActionItem {
                                    title: qsTr("Stop download")
                                    imageSource: "asset:///images/ic_stop.png"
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
            function startDownload(path) {
                _podcasts.download(showPage.feed, path);
            }
            function stopDownload(path) {
                _podcasts.cancelDownload(path);
            }
            function removeDownload(path) {
                _podcasts.removeDownload(path);
            }
            // Downloads (state "") or deletes (state "downloaded") the selected episodes.
            function forSelected(state) {
                var chosen = episodeList.selectionList();
                var paths = [];
                for (var i = 0; i < chosen.length; ++i) {
                    var item = episodeModel.data(chosen[i]);
                    if (item.state == state)
                        paths.push(item.path);
                }
                // The list changes with every download, so the selection is read first.
                episodeList.clearSelection();
                for (var j = 0; j < paths.length; ++j) {
                    if (state == "")
                        episodeList.startDownload(paths[j]);
                    else
                        episodeList.removeDownload(paths[j]);
                }
            }
        }
    }
    function fill() {
        showPage.subscribed = _podcasts.subscribed(showPage.feed);
        showPage.oldestFirst = _podcasts.oldestFirst(showPage.feed);
        var all = _podcasts.episodes(showPage.feed);
        var list = [];
        for (var k = 0; k < all.length; ++k)
            if (!showPage.onlyDownloaded || all[k].state == "downloaded")
                list.push(all[k]);
        episodeList.count = list.length;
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
