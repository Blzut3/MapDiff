#include "mapdiff.h"
#include "wad.h"

#include <cassert>
#include <cstdio>
#include <QDataStream>
#include <QImage>
#include <QSet>
#include <QString>
#include <QPainter>
#include <QPoint>
#include <QLabel>

struct Vertex
{
public:
	unsigned int num;
	qint16 x;
	qint16 y;

	// For "hashing"
	operator quint32() const { return (((quint32)(quint16)x)<<16)|(quint16)y; }
	bool operator==(const Vertex &other) const { return other.x == x && other.y == y; }
};

struct Linedef
{
public:
	quint16 v[2];
	quint16 flags;
	quint16 special;
	quint16 tag;
	quint16 side[2];

	quint64 getLocationHash(const QList<Vertex> &vert) const { return ((quint64)(quint32)vert[v[0]]<<32) | ((quint64)(quint32)vert[v[1]]); }
	bool operator==(const Linedef &other) const { return flags == other.flags && special == other.special && tag == other.tag; }
};

struct MapDiff::Private
{
public:
	WadFile *oldwad, *newwad;
	WadLump oldmap, newmap;

	// Vertexes
	QList<Vertex> vertexList[2];
	QSet<Vertex> addedVertexes;
	QSet<Vertex> removedVertexes;
	QPoint upperLeft, lowerRight;

	QList<Linedef> linedefList[2];
};

MapDiff::MapDiff(WadFile *oldwad, WadFile *newwad, const QString &map, const QString &map2) : d(new Private())
{
	d->oldwad = oldwad;
	d->newwad = newwad;

	d->oldmap = oldwad->lump(map);
	d->newmap = newwad->lump(map2);
	if(!d->oldmap.valid() || !d->newmap.valid())
	{
		printf("Map not present in one of the files.\n");
		return;
	}

	d->upperLeft = QPoint(65536, 65536);
	d->lowerRight = QPoint(-65536, -65536);

	loadVertexes();
	loadLines();
}

MapDiff::~MapDiff()
{
	delete d;
}

#include <QDebug>
void MapDiff::drawMap(QLabel *widget)
{
	unsigned int width = abs(d->lowerRight.x() - d->upperLeft.x()) + 1;
	unsigned int height = abs(d->lowerRight.y() - d->upperLeft.y()) + 1;
	int shiftx = -d->upperLeft.x();
	int shifty = -d->upperLeft.y();

	printf("Creating image of %dx%d (%d,%d) (%d,%d)\n", width, height, d->upperLeft.x(), d->upperLeft.y(), d->lowerRight.x(), d->lowerRight.y());
	QImage image(width, height, QImage::Format_RGB32);
	image.fill(0);

	QPainter painter(&image);

	// Draw the lines
	QHash<quint64, Linedef> commonLines;
	foreach(const Linedef &l, d->linedefList[0])
	{
		const Vertex &v1 = d->vertexList[0][l.v[0]];
		const Vertex &v2 = d->vertexList[0][l.v[1]];
		bool lineRemoved = d->removedVertexes.contains(v1) || d->removedVertexes.contains(v2);

		painter.setPen(lineRemoved ? QColor(255, 0, 0) : QColor(255, 255, 255));
		painter.drawLine(v1.x + shiftx, v1.y + shifty, v2.x + shiftx, v2.y + shifty);

		if(!lineRemoved)
			commonLines.insert(l.getLocationHash(d->vertexList[0]), l);
	}
	foreach(const Linedef &l, d->linedefList[1])
	{
		const Vertex &v1 = d->vertexList[1][l.v[0]];
		const Vertex &v2 = d->vertexList[1][l.v[1]];
		bool lineAdded = d->addedVertexes.contains(v1) || d->addedVertexes.contains(v2);

		painter.setPen(lineAdded ? QColor(0, 255, 0) : QColor(255, 255, 255));
		if(commonLines.contains(l.getLocationHash(d->vertexList[1])))
		{
			assert(l.getLocationHash(d->vertexList[1]) == commonLines[l.getLocationHash(d->vertexList[1])].getLocationHash(d->vertexList[0]));
			assert(!lineAdded);
			if(!(l == commonLines[l.getLocationHash(d->vertexList[1])]))
			{
				const Linedef &l2 = commonLines[l.getLocationHash(d->vertexList[1])];
				assert(d->vertexList[0][l2.v[0]].x == d->vertexList[1][l.v[0]].x);
				printf("Line changed (%d, %d) (%d, %d)\n", d->vertexList[1][l.v[0]].x, d->vertexList[1][l.v[0]].y, d->vertexList[1][l.v[1]].x, d->vertexList[1][l.v[1]].y);
				printf("\tflags %X -> %X\n\tspecial %u -> %u\n\ttag %u -> %u\n", l.flags, l2.flags, l.special, l2.special, l.tag, l2.tag);
				painter.setPen(QColor(0, 0, 255));
			}
		}

		painter.drawLine(v1.x + shiftx, v1.y + shifty, v2.x + shiftx, v2.y + shifty);
	}

	// Draw the vertexes
	foreach(const Vertex &v, d->vertexList[1])
	{
		image.setPixel(v.x + shiftx, v.y + shifty, 0xFFFFFF);
	}
	foreach(const Vertex &v, d->removedVertexes)
	{
		image.setPixel(v.x + shiftx, v.y + shifty, 0xFF0000);
	}
	foreach(const Vertex &v, d->addedVertexes)
	{
		image.setPixel(v.x + shiftx, v.y + shifty, 0x00FF00);
	}

	static bool doSave = true;
	if(doSave)
	{
		doSave = false;
		image.save("output.png");
	}
	widget->setPixmap(QPixmap::fromImage(image));
}

#define openlump(struct, ssize, lumpname, stream) \
	WadLump __lumps[2] = { \
		d->oldwad->lump(lumpname, d->oldmap), \
		d->newwad->lump(lumpname, d->newmap) \
	}; \
	for(unsigned int __i = 0;__i < 2; ++__i) \
	{ \
		__lumps[__i].open(QIODevice::ReadOnly); \
		QDataStream stream(&__lumps[__i]); \
		stream.setByteOrder(QDataStream::LittleEndian); \
		struct;\
		unsigned int __num = __lumps[__i].size()/ssize; \
		for(unsigned int __j = 0;__j < __num;++__j)
#define STRUCT_NUM __num
#define WAD_NUM __i
#define closelump() }

void MapDiff::loadLines()
{
	openlump(Linedef linedef, 14, "LINEDEFS", stream)
	{
		stream >>
			linedef.v[0] >> linedef.v[1] >>
			linedef.flags >> linedef.special >>
			linedef.tag >> linedef.side[0] >> linedef.side[1];
		d->linedefList[WAD_NUM].append(linedef);
	}
	closelump();
}

void MapDiff::loadVertexes()
{
	QSet<Vertex> vertexSets[2];

	openlump(Vertex vertex, 4, "VERTEXES", stream)
	{
		vertex.num = STRUCT_NUM;
		stream >> vertex.x >> vertex.y;

		d->vertexList[WAD_NUM].append(vertex);
		vertexSets[WAD_NUM].insert(vertex);

		// Update the bounds
		if(vertex.x < d->upperLeft.x())
			d->upperLeft.setX(vertex.x);
		if(vertex.y < d->upperLeft.y())
			d->upperLeft.setY(vertex.y);
		if(vertex.x > d->lowerRight.x())
			d->lowerRight.setX(vertex.x);
		if(vertex.y > d->lowerRight.y())
			d->lowerRight.setY(vertex.y);
	}
	closelump();

	d->addedVertexes = vertexSets[1] - vertexSets[0];
	d->removedVertexes = vertexSets[0] - vertexSets[1];
}
