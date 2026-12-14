#include <QApplication>
#include <QFile>
#include <QLineEdit>
#include <QTextStream>

static void appendLog(const QString& text)
{
	QFile file("/boot/home/qt-input-test.log");
	if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
		return;
	QTextStream stream(&file);
	stream << "text=" << text << "\n";
}

int main(int argc, char** argv)
{
	QApplication app(argc, argv);
	QLineEdit line;
	line.setWindowTitle("Altimit Qt Input Test");
	line.setGeometry(140, 0, 380, 194);
	QObject::connect(&line, &QLineEdit::textChanged,
		[](const QString& text) { appendLog(text); });
	appendLog("<started>");
	line.show();
	return app.exec();
}
