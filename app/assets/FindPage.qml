// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: findPage
    titleBar: TitleBar {
        title: qsTr("Find podcasts")
    }
    Container {
        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(2)
            TextField {
                id: searchField
                hintText: qsTr("Name of the show or feed address")
                input.submitKey: SubmitKey.Search
                input.onSubmitted: _podcasts.search(searchField.text)
            }
            Label {
                text: _podcasts.status
                visible: _podcasts.status != ""
                multiline: true
            }
            ActivityIndicator {
                running: _podcasts.busy
                visible: _podcasts.busy
                horizontalAlignment: HorizontalAlignment.Center
            }
        }
        ListView {
            dataModel: ArrayDataModel {
                id: resultModel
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
                var item = resultModel.data(indexPath);
                _podcasts.subscribe(item.feed, item.title);
            }
        }
    }
    function fill() {
        resultModel.clear();
        var list = _podcasts.results;
        for (var i = 0; i < list.length; ++i)
            resultModel.append(list[i]);
    }
    function onAdded(feed) {
        // Only while this page is in front: a subscription may finish later.
        if (nav.top != findPage) return;
        _player.section = 1;
        nav.openShow(feed, "");
    }
    onCreationCompleted: {
        _podcasts.resultsChanged.connect(findPage.fill);
        _podcasts.showAdded.connect(findPage.onAdded);
        findPage.fill();
        searchField.requestFocus();
    }
}
