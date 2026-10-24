// render/environment.cpp
#include "render/environment.h"

#include <GL/freeglut.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "config.h"
#include "math_utils.h"
#include "render/draw_utils.h"

namespace {

const Vec3 kUp{0.0f, 1.0f, 0.0f};

bool columnHasRack(const Grid& grid, int x) {
    for (int z = 0; z < grid.height(); ++z) {
        if (grid.isRack(x, z)) {
            return true;
        }
    }
    return false;
}

bool rowHasRack(const Grid& grid, int z) {
    for (int x = 0; x < grid.width(); ++x) {
        if (grid.isRack(x, z)) {
            return true;
        }
    }
    return false;
}

bool columnIsAisleBesideRack(const Grid& grid, int x) {
    if (columnHasRack(grid, x)) {
        return false;
    }
    return (x > 0 && columnHasRack(grid, x - 1)) ||
           (x + 1 < grid.width() && columnHasRack(grid, x + 1));
}

bool rowIsAisleBesideRack(const Grid& grid, int z) {
    if (rowHasRack(grid, z)) {
        return false;
    }
    return (z > 0 && rowHasRack(grid, z - 1)) ||
           (z + 1 < grid.height() && rowHasRack(grid, z + 1));
}

void drawFlatQuad(const Vec3& origin, const Vec3& uAxis, const Vec3& vAxis,
                  const float color[3]) {
    const Vec3 normal = normalize(cross(uAxis, vAxis));
    if (lengthSquared(normal) < 1.0e-12f) {
        return;
    }

    glDisable(GL_TEXTURE_2D);
    glColor3fv(color);
    glBegin(GL_QUADS);
    glNormal3f(normal.x, normal.y, normal.z);
    glVertex3f(origin.x, origin.y, origin.z);
    glVertex3f(origin.x + uAxis.x, origin.y + uAxis.y, origin.z + uAxis.z);
    glVertex3f(origin.x + uAxis.x + vAxis.x,
               origin.y + uAxis.y + vAxis.y,
               origin.z + uAxis.z + vAxis.z);
    glVertex3f(origin.x + vAxis.x, origin.y + vAxis.y, origin.z + vAxis.z);
    glEnd();
}

// Draws a strip on the floor. u runs along the strip, v across it; the
// perpendicular is chosen so cross(u, v) always points up (+Y). This lets the
// same lane texture work for both X-aligned and Z-aligned aisles.
void drawFloorStrip(TextureManager& textures, TextureId texture,
                    float x0, float z0, float x1, float z1,
                    float width, float metersPerRepeat, float y) {
    const Vec3 along{x1 - x0, 0.0f, z1 - z0};
    const float stripLength = length(along);
    if (stripLength <= 1.0e-4f) {
        return;
    }

    const Vec3 across = normalize(cross(kUp, along)) * width;
    const Vec3 origin{x0 - 0.5f * across.x, y, z0 - 0.5f * across.z};
    const int subdivisions = std::max(1, static_cast<int>(stripLength / 1.5f));

    textures.bind(texture);
    drawTexturedQuad(origin, along, across, metersPerRepeat, subdivisions, 1);
}

void drawFloor(TextureManager& textures) {
    textures.bind(TextureId::FloorConcrete);
    drawTexturedQuad(
        {cfg::kFloorOriginX, 0.0f, cfg::kFloorOriginZ},
        {0.0f, 0.0f, cfg::kFloorDepth},
        {cfg::kFloorWidth, 0.0f, 0.0f},
        cfg::kFloorMetersPerRepeat,
        cfg::kFloorSubdivZ,
        cfg::kFloorSubdivX);
    textures.unbind();
}

void drawWalls(TextureManager& textures) {
    textures.bind(TextureId::WallCorrugated);
    const float x0 = cfg::kFloorOriginX;
    const float x1 = x0 + cfg::kFloorWidth;
    const float z0 = cfg::kFloorOriginZ;
    const float z1 = z0 + cfg::kFloorDepth;
    const float h = cfg::kWallHeight;

    // Normals point into the warehouse. From an outside overview the near
    // walls and ceiling are therefore culled, giving a cutaway view; inside the
    // free-fly camera sees the textured surfaces normally.
    drawTexturedQuad({x0, 0.0f, z1}, {0.0f, 0.0f, -cfg::kFloorDepth}, {0.0f, h, 0.0f},
                     cfg::kWallMetersPerRepeat, cfg::kWallSubdivLength, cfg::kWallSubdivHeight);
    drawTexturedQuad({x1, 0.0f, z0}, {0.0f, 0.0f, cfg::kFloorDepth}, {0.0f, h, 0.0f},
                     cfg::kWallMetersPerRepeat, cfg::kWallSubdivLength, cfg::kWallSubdivHeight);
    drawTexturedQuad({x1, 0.0f, z1}, {-cfg::kFloorWidth, 0.0f, 0.0f}, {0.0f, h, 0.0f},
                     cfg::kWallMetersPerRepeat, cfg::kWallSubdivLength, cfg::kWallSubdivHeight);
    drawTexturedQuad({x0, 0.0f, z0}, {cfg::kFloorWidth, 0.0f, 0.0f}, {0.0f, h, 0.0f},
                     cfg::kWallMetersPerRepeat, cfg::kWallSubdivLength, cfg::kWallSubdivHeight);
    textures.unbind();
}

void drawCeiling(TextureManager& textures) {
    textures.bind(TextureId::CeilingPanel);
    drawTexturedQuad(
        {cfg::kFloorOriginX, cfg::kCeilingHeight, cfg::kFloorOriginZ},
        {cfg::kFloorWidth, 0.0f, 0.0f},
        {0.0f, 0.0f, cfg::kFloorDepth},
        cfg::kCeilingMetersPerRepeat,
        cfg::kCeilingSubdivX,
        cfg::kCeilingSubdivZ);
    textures.unbind();
}

void drawRacks(const Grid& grid, TextureManager& textures) {
    textures.bind(TextureId::RackSteel);
    const float cell = grid.cellSize();

    // Uprights live on rack-region boundary corners only. Testing the four
    // cells around each grid corner avoids duplicated uprights at shared cell
    // edges and leaves the interior of a rack block open.
    for (int gx = 0; gx <= grid.width(); ++gx) {
        for (int gz = 0; gz <= grid.height(); ++gz) {
            bool anyRack = false;
            bool anyOpen = false;
            for (int dz = -1; dz <= 0; ++dz) {
                for (int dx = -1; dx <= 0; ++dx) {
                    if (grid.isRack(gx + dx, gz + dz)) {
                        anyRack = true;
                    } else {
                        anyOpen = true;
                    }
                }
            }
            if (!anyRack || !anyOpen) {
                continue;
            }

            drawTexturedBox(
                {static_cast<float>(gx) * cell, 0.5f * cfg::kRackHeight,
                 static_cast<float>(gz) * cell},
                {cfg::kRackUprightSize, cfg::kRackHeight, cfg::kRackUprightSize},
                cfg::kRackMetersPerRepeat);
        }
    }

    const float beamHalf = 0.5f * cfg::kRackBeamHeight;
    for (const Int2& rack : grid.rackCells()) {
        const float cx = (static_cast<float>(rack.x) + 0.5f) * cell;
        const float cz = (static_cast<float>(rack.z) + 0.5f) * cell;

        for (int level = 0; level < grid.levels(); ++level) {
            const float beamY = grid.shelfHeight(level) - beamHalf;

            if (!grid.isRack(rack.x - 1, rack.z)) {
                drawTexturedBox(
                    {static_cast<float>(rack.x) * cell, beamY, cz},
                    {cfg::kRackBeamThickness, cfg::kRackBeamHeight, cell},
                    cfg::kRackMetersPerRepeat);
            }
            if (!grid.isRack(rack.x + 1, rack.z)) {
                drawTexturedBox(
                    {static_cast<float>(rack.x + 1) * cell, beamY, cz},
                    {cfg::kRackBeamThickness, cfg::kRackBeamHeight, cell},
                    cfg::kRackMetersPerRepeat);
            }
            if (!grid.isRack(rack.x, rack.z - 1)) {
                drawTexturedBox(
                    {cx, beamY, static_cast<float>(rack.z) * cell},
                    {cell, cfg::kRackBeamHeight, cfg::kRackBeamThickness},
                    cfg::kRackMetersPerRepeat);
            }
            if (!grid.isRack(rack.x, rack.z + 1)) {
                drawTexturedBox(
                    {cx, beamY, static_cast<float>(rack.z + 1) * cell},
                    {cell, cfg::kRackBeamHeight, cfg::kRackBeamThickness},
                    cfg::kRackMetersPerRepeat);
            }
        }

        // Top perimeter rail, slightly below the upright tips.
        if (!grid.isRack(rack.x - 1, rack.z)) {
            drawTexturedBox(
                {static_cast<float>(rack.x) * cell, cfg::kRackTopBeamY, cz},
                {cfg::kRackBeamThickness, cfg::kRackBeamHeight, cell},
                cfg::kRackMetersPerRepeat);
        }
        if (!grid.isRack(rack.x + 1, rack.z)) {
            drawTexturedBox(
                {static_cast<float>(rack.x + 1) * cell, cfg::kRackTopBeamY, cz},
                {cfg::kRackBeamThickness, cfg::kRackBeamHeight, cell},
                cfg::kRackMetersPerRepeat);
        }
        if (!grid.isRack(rack.x, rack.z - 1)) {
            drawTexturedBox(
                {cx, cfg::kRackTopBeamY, static_cast<float>(rack.z) * cell},
                {cell, cfg::kRackBeamHeight, cfg::kRackBeamThickness},
                cfg::kRackMetersPerRepeat);
        }
        if (!grid.isRack(rack.x, rack.z + 1)) {
            drawTexturedBox(
                {cx, cfg::kRackTopBeamY, static_cast<float>(rack.z + 1) * cell},
                {cell, cfg::kRackBeamHeight, cfg::kRackBeamThickness},
                cfg::kRackMetersPerRepeat);
        }
    }

    textures.unbind();
}

void drawPallets(TextureManager& textures) {
    textures.bind(TextureId::PalletWood);
    for (int i = 0; i < cfg::kPalletCount; ++i) {
        drawTexturedBox(
            {cfg::kPalletPositions[i][0], cfg::kPalletY, cfg::kPalletPositions[i][1]},
            {cfg::kPalletSize[0], cfg::kPalletSize[1], cfg::kPalletSize[2]},
            cfg::kPropMetersPerRepeat);
    }
    textures.unbind();

    // One carton staged on the first pallet makes the delivery area read as a
    // working bay rather than a set of empty platforms.
    textures.bind(TextureId::BoxCardboardA);
    drawTexturedBox(
        {cfg::kPalletPositions[0][0],
         cfg::kPalletSize[1] + 0.5f * cfg::kBoxSize[1],
         cfg::kPalletPositions[0][1]},
        {cfg::kBoxSize[0], cfg::kBoxSize[1], cfg::kBoxSize[2]},
        cfg::kPropMetersPerRepeat);
    textures.unbind();
}

void drawChargers(const Grid& grid, TextureManager& textures) {
    textures.bind(TextureId::RackSteel);
    for (const Int2& charger : grid.chargerCells()) {
        const Vec3 center = grid.cellCenter(charger.x, charger.z);
        drawTexturedBox(
            {center.x, 0.5f * cfg::kChargerBaseSize[1], center.z},
            {cfg::kChargerBaseSize[0], cfg::kChargerBaseSize[1], cfg::kChargerBaseSize[2]},
            cfg::kRackMetersPerRepeat);
    }
    textures.unbind();

    glDisable(GL_LIGHTING);
    for (const Int2& charger : grid.chargerCells()) {
        const Vec3 center = grid.cellCenter(charger.x, charger.z);
        const Vec3 origin{
            center.x - 0.5f * cfg::kChargerPanelSize[0],
            cfg::kChargerPanelY - 0.5f * cfg::kChargerPanelSize[1],
            center.z + cfg::kChargerPanelZOffset,
        };
        drawFlatQuad(origin,
                     {cfg::kChargerPanelSize[0], 0.0f, 0.0f},
                     {0.0f, cfg::kChargerPanelSize[1], 0.0f},
                     cfg::kChargerPanelColor);
    }
    glEnable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 1.0f);
}

void drawConveyorFrames(const Grid& grid, TextureManager& textures) {
    textures.bind(TextureId::RackSteel);
    const float cell = grid.cellSize();

    for (int z = 0; z < grid.height(); ++z) {
        int minX = grid.width();
        int maxX = -1;
        for (int x = 0; x < grid.width(); ++x) {
            if (grid.cellAt(x, z) == Cell::Bay) {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
            }
        }
        if (maxX < minX) {
            continue;
        }

        const float length = static_cast<float>(maxX - minX + 1) * cell -
                             2.0f * cfg::kConveyorEndMargin;
        const float startX = static_cast<float>(minX) * cell + cfg::kConveyorEndMargin;
        const float zc = (static_cast<float>(z) + 0.5f) * cell;
        const float railZ = 0.5f * cfg::kConveyorBeltWidth + cfg::kConveyorRailGap +
                            0.5f * cfg::kConveyorRailThickness;

        drawTexturedBox({startX + 0.5f * length, cfg::kConveyorFrameY, zc - railZ},
                        {length, cfg::kConveyorRailHeight, cfg::kConveyorRailThickness},
                        cfg::kRackMetersPerRepeat);
        drawTexturedBox({startX + 0.5f * length, cfg::kConveyorFrameY, zc + railZ},
                        {length, cfg::kConveyorRailHeight, cfg::kConveyorRailThickness},
                        cfg::kRackMetersPerRepeat);

        for (int i = 0; i < 3; ++i) {
            const float t = static_cast<float>(i) * 0.5f;
            drawTexturedBox(
                {startX + t * length, 0.5f * cfg::kConveyorFrameY, zc},
                {cfg::kConveyorLegSize, cfg::kConveyorFrameY, cfg::kConveyorLegSize},
                cfg::kRackMetersPerRepeat);
        }
    }

    textures.unbind();
}

void drawBeltTops(const Grid& grid) {
    const float cell = grid.cellSize();
    for (int z = 0; z < grid.height(); ++z) {
        int minX = grid.width();
        int maxX = -1;
        for (int x = 0; x < grid.width(); ++x) {
            if (grid.cellAt(x, z) == Cell::Bay) {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
            }
        }
        if (maxX < minX) {
            continue;
        }

        const float length = static_cast<float>(maxX - minX + 1) * cell -
                             2.0f * cfg::kConveyorEndMargin;
        const float startX = static_cast<float>(minX) * cell + cfg::kConveyorEndMargin;
        const float zc = (static_cast<float>(z) + 0.5f) * cell;

        drawTexturedQuad(
            {startX, cfg::kConveyorBeltY, zc - 0.5f * cfg::kConveyorBeltWidth},
            {0.0f, 0.0f, cfg::kConveyorBeltWidth},
            {length, 0.0f, 0.0f},
            cfg::kConveyorMetersPerRepeat,
            1,
            std::max(1, static_cast<int>(length / 1.5f)));
    }
}

void drawLightFixtures(const Grid& grid) {
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);

    const float cell = grid.cellSize();
    const float z0 = 0.5f * cell;
    const float z1 = (static_cast<float>(grid.height()) - 0.5f) * cell;

    for (int x = 0; x < grid.width(); ++x) {
        if (!columnIsAisleBesideRack(grid, x)) {
            continue;
        }
        const float xc = (static_cast<float>(x) + 0.5f) * cell;
        drawFlatQuad(
            {xc - 0.5f * cfg::kLightStripWidth, cfg::kLightStripY, z0},
            {cfg::kLightStripWidth, 0.0f, 0.0f},
            {0.0f, 0.0f, z1 - z0},
            cfg::kLightStripColor);
    }

    glEnable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 1.0f);
}

void drawDecals(const Grid& grid, TextureManager& textures) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1.0f, -1.0f);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    const float cell = grid.cellSize();
    const float decalY = cfg::kDecalY;

    int bayMinX = grid.width();
    int bayMaxX = -1;
    int bayMinZ = grid.height();
    int bayMaxZ = -1;
    for (const Int2& bay : grid.bayCells()) {
        bayMinX = std::min(bayMinX, bay.x);
        bayMaxX = std::max(bayMaxX, bay.x);
        bayMinZ = std::min(bayMinZ, bay.z);
        bayMaxZ = std::max(bayMaxZ, bay.z);
    }
    const bool hasBay = bayMaxX >= bayMinX && bayMaxZ >= bayMinZ;

    // Grime first so lane paint and hazard borders stay crisp on top.
    textures.bind(TextureId::FloorGrime);
    for (int i = 0; i < cfg::kGrimePatchCount; ++i) {
        const float x = cfg::kGrimePatchPositions[i][0];
        const float z = cfg::kGrimePatchPositions[i][1];
        const float s = cfg::kGrimePatchSize;
        drawTexturedQuad({x - 0.5f * s, decalY, z + 0.5f * s},
                         {s, 0.0f, 0.0f},
                         {0.0f, 0.0f, -s},
                         cfg::kGrimeMetersPerRepeat, 2, 2);
    }
    textures.unbind();

    // A tinted, alpha-blended bay apron marks the delivery zone even where the
    // conveyor frames hide the floor.
    if (hasBay) {
        const float bx0 = static_cast<float>(bayMinX) * cell + cfg::kBayDecalInset;
        const float bx1 = static_cast<float>(bayMaxX + 1) * cell - cfg::kBayDecalInset;
        const float bz0 = static_cast<float>(bayMinZ) * cell + cfg::kBayDecalInset;
        const float bz1 = static_cast<float>(bayMaxZ + 1) * cell - cfg::kBayDecalInset;
        glDisable(GL_TEXTURE_2D);
        glColor4fv(cfg::kBayDecalColor);
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 1.0f, 0.0f);
        glVertex3f(bx0, decalY + cfg::kBayApronLift, bz1);
        glVertex3f(bx1, decalY + cfg::kBayApronLift, bz1);
        glVertex3f(bx1, decalY + cfg::kBayApronLift, bz0);
        glVertex3f(bx0, decalY + cfg::kBayApronLift, bz0);
        glEnd();
        glEnable(GL_TEXTURE_2D);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    }

    // Lane paint down every aisle that borders a rack block.
    for (int x = 0; x < grid.width(); ++x) {
        if (!columnIsAisleBesideRack(grid, x)) {
            continue;
        }
        const float xc = (static_cast<float>(x) + 0.5f) * cell;
        drawFloorStrip(textures, TextureId::FloorLane,
                       xc, 0.5f * cell, xc, (static_cast<float>(grid.height()) - 0.5f) * cell,
                       cfg::kLaneWidth, cfg::kLaneMetersPerRepeat, decalY + cfg::kDecalLayerStep);
    }
    for (int z = 0; z < grid.height(); ++z) {
        if (!rowIsAisleBesideRack(grid, z)) {
            continue;
        }
        const float zc = (static_cast<float>(z) + 0.5f) * cell;
        drawFloorStrip(textures, TextureId::FloorLane,
                       0.5f * cell, zc, (static_cast<float>(grid.width()) - 0.5f) * cell, zc,
                       cfg::kLaneWidth, cfg::kLaneMetersPerRepeat, decalY + cfg::kDecalLayerStep);
    }

    // Charger hazard squares.
    for (const Int2& charger : grid.chargerCells()) {
        const Vec3 center = grid.cellCenter(charger.x, charger.z);
        const float s = cfg::kChargerHazardSize;
        textures.bind(TextureId::FloorHazard);
        drawTexturedQuad({center.x - 0.5f * s, decalY, center.z + 0.5f * s},
                         {s, 0.0f, 0.0f},
                         {0.0f, 0.0f, -s},
                         cfg::kHazardMetersPerRepeat, 1, 1);
        textures.unbind();
    }

    // Hazard border around the delivery bay.
    if (hasBay) {
        const float x0 = static_cast<float>(bayMinX) * cell;
        const float x1 = static_cast<float>(bayMaxX + 1) * cell;
        const float z0 = static_cast<float>(bayMinZ) * cell;
        const float z1 = static_cast<float>(bayMaxZ + 1) * cell;
        drawFloorStrip(textures, TextureId::FloorHazard, x0, z0, x1, z0,
                       cfg::kBayHazardWidth, cfg::kHazardMetersPerRepeat, decalY + cfg::kHazardDecalLift);
        drawFloorStrip(textures, TextureId::FloorHazard, x0, z1, x1, z1,
                       cfg::kBayHazardWidth, cfg::kHazardMetersPerRepeat, decalY + cfg::kHazardDecalLift);
        drawFloorStrip(textures, TextureId::FloorHazard, x0, z0, x0, z1,
                       cfg::kBayHazardWidth, cfg::kHazardMetersPerRepeat, decalY + cfg::kHazardDecalLift);
        drawFloorStrip(textures, TextureId::FloorHazard, x1, z0, x1, z1,
                       cfg::kBayHazardWidth, cfg::kHazardMetersPerRepeat, decalY + cfg::kHazardDecalLift);
    }

    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    textures.unbind();
}

}  // namespace

void Environment::build(const Grid& grid, TextureManager& textures) {
    shutdown();

    staticList_ = glGenLists(1);
    glNewList(staticList_, GL_COMPILE);
    glColor3f(1.0f, 1.0f, 1.0f);
    drawFloor(textures);
    drawWalls(textures);
    drawCeiling(textures);
    drawRacks(grid, textures);
    drawPallets(textures);
    drawChargers(grid, textures);
    drawConveyorFrames(grid, textures);
    drawLightFixtures(grid);
    textures.unbind();
    glEnable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    glEndList();

    beltList_ = glGenLists(1);
    glNewList(beltList_, GL_COMPILE);
    drawBeltTops(grid);
    glEndList();

    std::printf("[env] static display list + animated belt list compiled\n");
    std::fflush(stdout);
}

void Environment::renderStatic() const {
    if (staticList_ == 0) {
        return;
    }
    glColor3f(1.0f, 1.0f, 1.0f);
    glCallList(staticList_);
    glColor3f(1.0f, 1.0f, 1.0f);
}

void Environment::renderInventory(const Grid& grid, TextureManager& textures) const {
    static const TextureId kVariants[3] = {
        TextureId::BoxCardboardA,
        TextureId::BoxCardboardB,
        TextureId::BoxCardboardC,
    };

    glColor3f(1.0f, 1.0f, 1.0f);

    // A steel shelf plate under each occupied slot. Drawing only occupied
    // plates keeps empty rack cells open so the levels below remain visible
    // from the overview camera, while boxes no longer appear to float between
    // the perimeter beams.
    textures.bind(TextureId::RackSteel);
    for (const Int2& rack : grid.rackCells()) {
        const Vec3 center = grid.cellCenter(rack.x, rack.z);
        for (int level = 0; level < grid.levels(); ++level) {
            if (!grid.slot(rack.x, rack.z, level).occupied) {
                continue;
            }
            drawTexturedBox(
                {center.x,
                 grid.shelfHeight(level) - 0.5f * cfg::kShelfPlateThickness,
                 center.z},
                {grid.cellSize() - cfg::kShelfPlateMargin,
                 cfg::kShelfPlateThickness,
                 grid.cellSize() - cfg::kShelfPlateMargin},
                cfg::kRackMetersPerRepeat);
        }
    }
    textures.unbind();

    for (int variant = 0; variant < 3; ++variant) {
        textures.bind(kVariants[variant]);
        for (const Int2& rack : grid.rackCells()) {
            for (int level = 0; level < grid.levels(); ++level) {
                const Slot& s = grid.slot(rack.x, rack.z, level);
                if (!s.occupied || s.variant != variant) {
                    continue;
                }
                drawTexturedBox(grid.slotCenter(rack.x, rack.z, level),
                                {cfg::kBoxSize[0], cfg::kBoxSize[1], cfg::kBoxSize[2]},
                                cfg::kPropMetersPerRepeat);
            }
        }
        textures.unbind();
    }
}

void Environment::renderAnimated(TextureManager& textures, double timeSeconds) const {
    if (beltList_ == 0) {
        return;
    }

    textures.bind(TextureId::ConveyorBelt);
    glColor3f(1.0f, 1.0f, 1.0f);

    const float scroll = static_cast<float>(
        std::fmod(timeSeconds * static_cast<double>(cfg::kConveyorScrollSpeed), 1.0));
    glMatrixMode(GL_TEXTURE);
    glPushMatrix();
    glLoadIdentity();
    glTranslatef(0.0f, scroll, 0.0f);
    glMatrixMode(GL_MODELVIEW);

    glCallList(beltList_);

    glMatrixMode(GL_TEXTURE);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    textures.unbind();
}

void Environment::renderDecals(const Grid& grid, TextureManager& textures) const {
    drawDecals(grid, textures);
}

void Environment::shutdown() {
    if (staticList_ != 0) {
        glDeleteLists(staticList_, 1);
        staticList_ = 0;
    }
    if (beltList_ != 0) {
        glDeleteLists(beltList_, 1);
        beltList_ = 0;
    }
}
