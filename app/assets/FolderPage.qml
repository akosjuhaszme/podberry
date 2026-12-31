// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: folderPage
    property string folder: ""
    property string folderTitle: ""
    titleBar: TitleBar {
        title: folderPage.folderTitle
    }
    shortcuts: [
        Shortcut { key: "Space"; onTriggered: if (_player.hasCurrent) _player.togglePlay() },
        Shortcut { key: "t"; onTriggered: fileList.scrollToPosition(ScrollPosition.Beginning, ScrollAnimation.Smooth) },
        Shortcut { key: "b"; onTriggered: fileList.scrollToPosition(ScrollPosition.End, ScrollAnimation.Smooth) }
    ]
    Container {
        ListView {
            id: fileList
            dataModel: ArrayDataModel {
                id: fileModel
            }
            listItemComponents: [
                ListItemComponent {
                    type: ""
                    StandardListItem {
                        id: fileItem
                        title: ListItemData.title
                        description: ListItemData.description
                        contextActions: [
                            ActionSet {
                                title: ListItemData.title
                                ActionItem {
                                    title: qsTr("Start from the beginning")
                                    imageSource: "asset:///images/ic_start.png"
                                    onTriggered: fileItem.ListItem.view.startOver(ListItemData.path)
                                }
                                ActionItem {
                                    title: qsTr("Mark as finished")
                                    imageSource: "asset:///images/ic_check.png"
                                    onTriggered: fileItem.ListItem.view.setFinished(ListItemData.path)
                                }
                            }
                        ]
                    }
                }
            ]
            onTriggered: {
                var item = fileModel.data(indexPath);
                _player.open(item.path);
                nav.push(playerPageDefinition.createObject());
            }
            function startOver(path) {
                _player.startOver(path);
            }
            function setFinished(path) {
                _player.setFinished(path);
            }
        }
    }
    function fill() {
        var list = _player.files(folderPage.folder);
        // Same files: only refresh the texts, so the list keeps its scroll position.
        if (list.length == fileModel.size()) {
            for (var i = 0; i < list.length; ++i)
                fileModel.replace(i, list[i]);
            return;
        }
        fileModel.clear();
        for (var j = 0; j < list.length; ++j)
            fileModel.append(list[j]);
    }
    onCreationCompleted: _player.filesChanged.connect(folderPage.fill)
}
