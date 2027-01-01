// SPDX-License-Identifier: MIT
// Picks one of the icons the player has for an input (spec 012).
import QtQuick 2.0
import Sailfish.Silica 1.0

Page {
    id: page

    property string title
    property var choices: []    // each: value, image
    property string current

    signal picked(string value)

    allowedOrientations: Orientation.All

    SilicaGridView {
        id: grid

        anchors.fill: parent
        cellWidth: Math.floor(width / Math.floor(width / Theme.itemSizeExtraLarge))
        cellHeight: cellWidth
        header: PageHeader { title: page.title }
        model: page.choices

        delegate: GridItem {
            id: item

            highlighted: down || modelData.value === page.current
            onClicked: {
                if (modelData.value !== page.current) {
                    page.picked(modelData.value)
                }
                pageStack.pop()
            }

            HighlightImage {
                anchors.centerIn: parent
                width: Theme.iconSizeMedium
                height: Theme.iconSizeMedium
                sourceSize.width: width
                sourceSize.height: height
                fillMode: Image.PreserveAspectFit
                color: Theme.primaryColor
                highlighted: item.highlighted
                source: modelData.image
            }
        }

        VerticalScrollDecorator {}
    }
}
