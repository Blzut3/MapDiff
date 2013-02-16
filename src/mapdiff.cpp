#include "mapdiff.h"
#include "wad.h"

#include <cstdio>
#include <QDataStream>
#include <QImage>
#include <QSet>
#include <QString>
#include <QPoint>
#include <QLabel>

struct Vertex
{
public:
	unsigned int num;
	qint16 x;
	qint16 y;

	// For "hashing"
	operator quint32() const { return (((quint32)x)<<16)|y; }
	bool operator==(const Vertex &other) const { return other.x == x && other.y == y; }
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

	loadVertexes();
}

MapDiff::~MapDiff()
{
	delete d;
}

void MapDiff::drawMap(QLabel *widget)
{
	unsigned int width = abs(d->lowerRight.x() - d->upperLeft.x()) + 1;
	unsigned int height = abs(d->lowerRight.y() - d->upperLeft.y()) + 1;
	int shiftx = -d->upperLeft.x();
	int shifty = -d->upperLeft.y();

	printf("Creating image of %dx%d (%d,%d) (%d,%d)\n", width, height, d->upperLeft.x(), d->upperLeft.y(), d->lowerRight.x(), d->lowerRight.y());
	QImage image(width, height, QImage::Format_RGB32);
	image.fill(0);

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

	widget->setPixmap(QPixmap::fromImage(image));
}

void MapDiff::loadVertexes()
{
	WadLump vertexes[2] = {
		d->oldwad->lump("VERTEXES", d->oldmap),
		d->newwad->lump("VERTEXES", d->newmap)
	};
	QSet<Vertex> vertexSets[2];

	for(unsigned int i = 0;i < 2;++i)
	{
		vertexes[i].open(QIODevice::ReadOnly);
		QDataStream stream(&vertexes[i]);
		stream.setByteOrder(QDataStream::LittleEndian);

		unsigned int num = vertexes[i].size()/4;
		for(unsigned int v = 0;v < num;++v)
		{
			Vertex vertex;
			vertex.num = v;
			stream >> vertex.x >> vertex.y;

			d->vertexList[i].append(vertex);
			vertexSets[i].insert(vertex);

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
	}

	d->addedVertexes = vertexSets[1] - vertexSets[0];
	d->removedVertexes = vertexSets[0] - vertexSets[1];
}
