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
                _podcasts.preview(item.feed, item.title);
            }
        }
    }
    function fill() {
        resultModel.clear();
        var list = _podcasts.results;
        for (var i = 0; i < list.length; ++i)
            resultModel.append(list[i]);
    }
    function onReady(feed) {
        // Only while this page is in front: the answer may come later.
        if (nav.top != findPage) return;
        nav.openShow(feed);
    }
    onCreationCompleted: {
        _podcasts.resultsChanged.connect(findPage.fill);
        _podcasts.showReady.connect(findPage.onReady);
        findPage.fill();
        searchField.requestFocus();
    }
}
