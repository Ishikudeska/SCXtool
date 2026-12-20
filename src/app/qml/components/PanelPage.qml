import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One scrolling tab of a TabbedPanel; lays its children out in a column.
ScrollView {
    id: page

    default property alias content: column.data

    clip: true
    contentWidth: availableWidth

    ColumnLayout {
        id: column
        width: page.availableWidth - 4
        spacing: 8
    }
}
