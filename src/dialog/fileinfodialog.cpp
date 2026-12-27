/*==============================================================================
** Copyright (C) 2026-2029 WingSummer
**
** This program is free software: you can redistribute it and/or modify it under
** the terms of the GNU Affero General Public License as published by the Free
** Software Foundation, version 3.
**
** This program is distributed in the hope that it will be useful, but WITHOUT
** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
** FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more
** details.
**
** You should have received a copy of the GNU Affero General Public License
** along with this program. If not, see <https://www.gnu.org/licenses/>.
** =============================================================================
*/

#include "fileinfodialog.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QMimeDatabase>
#include <QPicture>
#include <QTextBrowser>
#include <QVBoxLayout>

#include "utilities.h"

FileInfoDialog::FileInfoDialog(const QString &filename, const QSize &gifSize,
                               const QString &comment, QWidget *parent)
    : QDialog(parent) {
    static const QString dfmt("yyyy/MM/dd hh:mm:ss ddd");

    auto layout = new QVBoxLayout(this);

    auto b = new QTextBrowser(this);

    if (!filename.isEmpty()) {
        QFileInfo finfo(filename);
        b->append(tr("File Name:") + finfo.fileName());
        b->append(tr("Size:") + QStringLiteral("%1 x %2")
                                    .arg(gifSize.width())
                                    .arg(gifSize.height()));
        b->append(tr("Comment:") + comment);
        b->append(tr("File Path:") + finfo.filePath());
        b->append(tr("File Size:") +
                  Utilities::processBytesCount(finfo.size()));
        b->append(
            tr("Creation Time:") +
            finfo.fileTime(QFile::FileTime::FileBirthTime).toString(dfmt));
        b->append(
            tr("Access Time:") +
            finfo.fileTime(QFile::FileTime::FileAccessTime).toString(dfmt));
        b->append(tr("Modification Time:") +
                  finfo.fileTime(QFile::FileTime::FileModificationTime)
                      .toString(dfmt));
        b->append(tr("Last Read:") + finfo.lastRead().toString(dfmt));
        b->append(tr("Last Modified:") + finfo.lastModified().toString(dfmt));
    } else {
        b->append(tr("File Name:") + tr("<New File>"));
        b->append(tr("Size:") + (gifSize.isValid() ? QStringLiteral("%1 x %2")
                                                         .arg(gifSize.width())
                                                         .arg(gifSize.height())
                                                   : QStringLiteral("-")));
        b->append(tr("Comment:") + comment);
    }

    layout->addWidget(b);

    adjustSize();

    setWindowTitle(tr("File Info"));
    setWindowIcon(ICONRES(QStringLiteral("info")));
    this->resize(500, 450);
}

FileInfoDialog::~FileInfoDialog() {}
