// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KisResourceModel.h>
#include <KisResourceTypes.h>
#include <KisTagModel.h>
#include <KisTagResourceModel.h>
#include <QFileInfo>
#include <QComboBox>
#include <QInputDialog>
#include <QMap>
#include <QMessageBox>

namespace FlowBrushTags {
using Brushes = QMap<QString,QVector<int>>;

// A bundle may contain both paint presets and their brush tips. Krita keeps
// separate tag namespaces, even when the user gives them the same name.
inline bool apply(QWidget *parent, const Brushes &brushes, const QString &pack = {})
{
    QStringList names;
    QMap<QString,QMap<QString,KisTagSP>> existing;
    for (auto it=brushes.cbegin(); it!=brushes.cend(); ++it) {
        KisTagModel tags(it.key());
        for (int row=0; row<tags.rowCount(); ++row) {
            const auto tag = tags.tagForIndex(tags.index(row,0));
            if (tag && tag->id()>=0) {
                existing[it.key()].insert(tag->name(),tag);
                names.append(tag->name());
            }
        }
    }
    names.removeDuplicates();
    names.sort(Qt::CaseInsensitive);
    names.prepend(QString());
    QInputDialog dialog(parent);
    dialog.setWindowTitle(i18n("Tag Brushes"));
    dialog.setLabelText(pack.isEmpty() ? i18n("Choose a tag or enter a new one")
                                        : i18n("Choose or enter a tag for %1",pack));
    dialog.setComboBoxItems(names);
    dialog.setComboBoxEditable(true);
    if (auto *combo = dialog.findChild<QComboBox*>()) combo->setCompleter(nullptr);
    dialog.setOkButtonText(i18n("Apply Tag"));
    dialog.setCancelButtonText(pack.isEmpty() ? i18n("Cancel") : i18n("No Tag"));
    if (dialog.exec()!=QDialog::Accepted) return false;
    const QString name = dialog.textValue().trimmed();
    if (name.isEmpty()) return false;

    for (auto it=brushes.cbegin(); it!=brushes.cend(); ++it) {
        KisTagModel tags(it.key());
        auto tag = existing.value(it.key()).value(name);
        if (!tag) tag = tags.addTag(name,false,{});
        KisTagResourceModel links(it.key());
        if (!tag || tag->id()<0 || !links.tagResources(tag,it.value())) {
            QMessageBox::warning(parent,i18n("Tag Brushes"),i18n("Could not apply %1 to all the brushes.",name));
            return false;
        }
    }
    return true;
}

inline void imported(QWidget *parent, const QString &filename)
{
    const QString pack = QFileInfo(filename).fileName();
    Brushes brushes;
    for (const QString &type : {ResourceType::PaintOpPresets,ResourceType::Brushes}) {
        KisResourceModel resources(type);
        for (int row=0; row<resources.rowCount(); ++row) {
            const auto index = resources.index(row,0);
            if (index.data(Qt::UserRole+KisAbstractResourceModel::Location).toString()==pack)
                brushes[type].append(index.data(Qt::UserRole+KisAbstractResourceModel::Id).toInt());
        }
    }
    if (!brushes.isEmpty()) apply(parent,brushes,pack);
}
}
