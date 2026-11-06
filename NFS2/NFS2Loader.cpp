#include "NFS2Loader.h"
#include "../NFS3/PS1/TrackSky.h"
#include "CarArchive.h"
#include "CarMaterials.h"
#include "PerformanceData.h"
#include "TextureMapping.h"
#include "TrackAnimation.h"
#include "TrackSky.h"

#include "Common/Logging.h"
#include "Common/TextureUtils.h"

#include <array>

namespace LibOpenNFS::NFS2 {
    template <typename Platform> bool Loader<Platform>::IsDriveableCar(std::string const &basePath) {
        GeoFile<Platform> geo;
        if (!LoadCarGeometry(basePath, geo))
            return false;
        constexpr unsigned wheel = std::is_same_v<Platform, PS1> ? 14 : 12;
        if (geo.blocks.size() <= wheel + 7 || !geo.blocks[1].header.nPolygons)
            return false;
        for (unsigned i = wheel; i < wheel + 8; i += 2)
            if (!geo.blocks[i].header.nPolygons && !geo.blocks[i + 1].header.nPolygons)
                return false;
        return std::filesystem::is_regular_file(basePath + ".qfs") || std::filesystem::is_regular_file(basePath + ".psh");
    }

    template <typename Platform>
    Car Loader<Platform>::LoadCar(std::string const &carBasePath, std::string const &carOutPath, NFSVersion nfsVersion) {
        std::filesystem::path p(carBasePath);
        std::string carName = p.filename().string();

        std::string geoPath = carBasePath + ".geo";
        std::string pshPath = carBasePath + ".psh";
        std::string qfsPath = carBasePath + ".qfs";

        Shared::FshArchive archive;
        bool const playStation = nfsVersion == NFSVersion::NFS_2_PS1 || nfsVersion == NFSVersion::NFS_3_PS1;
        auto const texturePath = playStation || !std::filesystem::is_regular_file(qfsPath) ? pshPath : qfsPath;
        if (!archive.Load(texturePath))
            throw std::runtime_error("Cannot load car textures: " + archive.LastError());
        std::map<std::string, uint32_t> textureIds;
        std::map<uint32_t, TrackTextureAsset> textures;
        // A neutral paint material also covers flat faces without a bitmap.
        textures.emplace(0, TrackTextureAsset(0, 1, 1, {180, 180, 180, PrimaryPaintAlpha}));
        for (auto const &texture : archive.Textures()) {
            uint32_t const id = static_cast<uint32_t>(textures.size());
            textureIds.emplace(texture.Name(), id);
            textures.emplace(id, DecodeCarTexture(texture, id));
        }
        GeoFile<Platform> geoFile;
        if (!LoadCarGeometry(carBasePath, geoFile))
            throw std::runtime_error("Could not load GEO file: " + geoPath);

        Car::MetaData carData = _ParseGEOModels(geoFile, textureIds, textures);
        carData.name = carName;
        carData.paintAlphaCodes = {PrimaryPaintAlpha, SecondaryPaintAlpha, -1, -1};
        carData.colours = {{"Red", {1.f, .08f, .04f, 1}},     {"Blue", {.08f, .25f, 1.f, 1}},   {"Yellow", {1.f, .85f, .08f, 1}},
                           {"Silver", {.85f, .85f, .85f, 1}}, {"Black", {.15f, .15f, .15f, 1}}, {"White", {1, 1, 1, 1}}};
        for (auto &colour : carData.colours)
            colour.colourSecondary = {.35f, .35f, .35f, 1.f};
        Car car(carData, nfsVersion, carName, true);
        car.textures = std::move(textures);
        if (playStation) {
            auto const base = p.parent_path() / ("zp" + carName.substr(1));
            auto performance = LoadPerformanceData(base.string() + ".dat");
            if (!performance)
                performance = LoadPerformanceData(base.string() + ".qda");
            if (performance)
                car.physicsData = *performance;
        }
        if (nfsVersion == NFSVersion::NFS_2 || nfsVersion == NFSVersion::NFS_2_SE) {
            auto const filename = "p" + carName + ".dat";
            auto performance = LoadPerformanceData(p.parent_path().parent_path().parent_path() / "sim/cardata" / filename);
            if (!performance)
                performance = LoadPerformanceData(p.parent_path() / filename);
            if (!performance)
                performance = LoadPerformanceData(p.parent_path().parent_path().parent_path() / "sim/cardata" / ("p" + carName + ".qda"));
            if (!performance)
                performance = ReadPerformanceData(ReadCarArchiveEntry(p, filename));
            if (performance)
                car.physicsData = std::move(*performance);
        }
        return car;
    }

    template <> Track Loader<PC>::LoadTrack(NFSVersion nfsVersion, std::string const &trackBasePath) {
        LogInfo("Loading Track located at %s", trackBasePath.c_str());
        std::filesystem::path p(trackBasePath);
        Track track(nfsVersion, p.filename().string(), trackBasePath);

        std::string trkPath, colPath, canPath;
        trkPath = trackBasePath + ".trk";
        colPath = trackBasePath + ".col";

        switch (nfsVersion) {
        case NFSVersion::NFS_2:
        case NFSVersion::NFS_2_SE:
            canPath = p.parent_path().parent_path().string() + "/data/pc/" + track.name + "00.can";
            break;
        case NFSVersion::NFS_2_PS1:
            canPath = trackBasePath + "00.can";
            break;
        default:
            ASSERT(false, "Attempting to load unknown NFS version with NFS2 PC Track parser");
        }

        TrkFile<PC> trkFile;
        ColFile<PC> colFile;
        Shared::CanFile canFile;

        ASSERT(Shared::CanFile::Load(canPath, canFile),
               "Could not load CAN file (camera animation): " << canPath); // Load camera intro/outro animation data
        ASSERT(TrkFile<PC>::Load(trkPath, trkFile, track.nfsVersion),
               "Could not load TRK file: " << trkPath); // Load TRK file to get track block specific data
        ASSERT(ColFile<PC>::Load(colPath, colFile, track.nfsVersion),
               "Could not load COL file: " << colPath); // Load Catalogue file to get global (non block specific) data

        track.nBlocks = trkFile.nBlocks;
        track.cameraAnimation = canFile.animPoints;
        track.cameraAnimationTicksPerFrame = canFile.ticksPerFrame;
        track.trackTextureAssets = _ParseTextures(track);
        if (nfsVersion == NFSVersion::NFS_2 || nfsVersion == NFSVersion::NFS_2_SE || nfsVersion == NFSVersion::NFS_2_PS1)
            track.sky = std::make_shared<Shared::TrackSky>(LoadSky(track));
        track.trackBlocks = _ParseTRKModels(trkFile, colFile, track);
        track.globalObjects = _ParseCOLModels(colFile, track);
        track.virtualRoad = _ParseVirtualRoad(colFile);

        LogInfo("Track loaded successfully");

        return track;
    }

    template <> Track Loader<PS1>::LoadTrack(NFSVersion const nfsVersion, std::string const &trackBasePath) {
        LogInfo("Loading Track located at %s", trackBasePath.c_str());
        std::filesystem::path p(trackBasePath);
        Track track(nfsVersion, p.filename().string(), trackBasePath);

        std::string trkPath = trackBasePath + ".trk";
        std::string colPath = trackBasePath + ".col";
        colPath.replace(colPath.find("zz"), 2, "");

        TrkFile<PS1> trkFile;
        ColFile<PS1> colFile;

        ASSERT(TrkFile<PS1>::Load(trkPath, trkFile, nfsVersion),
               "Could not load TRK file: " << trkPath); // Load TRK file to get track block specific data
        ASSERT(ColFile<PS1>::Load(colPath, colFile, nfsVersion),
               "Could not load COL file: " << colPath); // Load Catalogue file to get global (non block specific) data

        track.nBlocks = trkFile.nBlocks;
        track.trackTextureAssets = _ParseTextures(track);
        if (nfsVersion == NFSVersion::NFS_3_PS1)
            track.sky = std::make_shared<Shared::TrackSky>(NFS3::PS1::LoadSky(track));
        track.trackBlocks = _ParseTRKModels(trkFile, colFile, track);
        track.globalObjects = _ParseCOLModels(colFile, track);
        track.virtualRoad = _ParseVirtualRoad(colFile);

        LogInfo("Track loaded successfully");

        return track;
    }

    template <typename Platform>
    Car::MetaData Loader<Platform>::_ParseGEOModels(GeoFile<Platform> const &geoFile, std::map<std::string, uint32_t> const &textureIds,
                                                    std::map<uint32_t, TrackTextureAsset> &textures) {
        struct Mesh {
            std::vector<glm::vec3> vertices, normals;
            std::vector<glm::vec2> uvs;
            std::vector<uint32_t> textures, indices;
        };
        std::array<Mesh, 5> meshes;
        std::map<std::pair<unsigned, unsigned>, unsigned> paintedMaterials;
        constexpr unsigned firstWheel = std::is_same_v<Platform, PS1> ? 14 : 12;
        unsigned maxWidth = 1, maxHeight = 1;
        for (auto const &[id, texture] : textures) {
            maxWidth = std::max(maxWidth, texture.width);
            maxHeight = std::max(maxHeight, texture.height);
        }
        for (auto const &block : geoFile.blocks) {
            if (block.partIdx >= firstWheel + 8)
                break; // Render the highest-detail model only.
            unsigned const group = block.partIdx < firstWheel ? 0 : 1 + (block.partIdx - firstWheel) / 2;
            auto &mesh = meshes[group];
            auto const origin = glm::vec3(block.header.position) * PositionMetres;
            for (auto const &polygon : block.polygons) {
                std::array<unsigned, 4> vertex{};
                uint32_t flags;
                if constexpr (std::is_same_v<Platform, PS1>) {
                    std::copy_n(polygon.vertex_idx, 4, vertex.begin());
                    flags = polygon.type;
                } else {
                    std::copy_n(polygon.vertex, 4, vertex.begin());
                    flags = polygon.texMapType;
                }
                for (auto index : vertex)
                    if (index >= block.vertices.size())
                        throw std::runtime_error("GEO polygon vertex out of range");
                auto found = textureIds.find(std::string(polygon.texName, 4));
                unsigned textureId = found == textureIds.end() ? 0 : found->second;
                if constexpr (std::is_same_v<Platform, PS1>) {
                    auto const index = polygon.colour_idx[0];
                    if (index < block.colours.size()) {
                        auto const colour = block.colours[index];
                        // PS1 GEO assigns paint to a face independently of its
                        // greyscale bitmap: green selects primary, blue secondary.
                        unsigned const selector = PaintSelector(colour);
                        if (selector) {
                            auto const key = std::pair(textureId, selector);
                            auto material = paintedMaterials.find(key);
                            if (material == paintedMaterials.end()) {
                                auto variant = textures.at(textureId);
                                variant.id = static_cast<uint32_t>(textures.size());
                                for (size_t pixel = 3; pixel < variant.data.size(); pixel += 4)
                                    if (variant.data[pixel])
                                        variant.data[pixel] = static_cast<uint8_t>(selector);
                                material = paintedMaterials.emplace(key, variant.id).first;
                                textures.emplace(variant.id, std::move(variant));
                            }
                            textureId = material->second;
                        }
                    }
                }
                auto const &texture = textures.at(textureId);
                float const u0 = .5f / maxWidth, v0 = .5f / maxHeight;
                float const u1 = (texture.width - .5f) / maxWidth, v1 = (texture.height - .5f) / maxHeight;
                std::array<glm::vec2, 4> uv{{{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}}};
                bool const triangle = vertex[2] == vertex[3];
                if (triangle ? !(flags & 2) : (flags & 2))
                    for (auto &corner : uv)
                        corner.y = v0 + v1 - corner.y;
                // Mirrored faces have the opposite winding and texture handedness.
                std::array<unsigned, 6> corners =
                    (flags & 4) ? std::array<unsigned, 6>{0, 2, 1, 0, 3, 2} : std::array<unsigned, 6>{0, 1, 2, 0, 2, 3};
                unsigned const count = triangle ? 3 : 6;
                for (unsigned triangle = 0; triangle < count; triangle += 3) {
                    std::array<glm::vec3, 3> positions;
                    for (unsigned j = 0; j < 3; ++j)
                        positions[j] = glm::vec3(block.vertices[vertex[corners[triangle + j]]]) * VertexMetres + origin;
                    auto normal = glm::cross(positions[1] - positions[0], positions[2] - positions[0]);
                    if (glm::dot(normal, normal) < 1e-12f)
                        continue;
                    normal = glm::normalize(normal);
                    for (unsigned j = 0; j < 3; ++j) {
                        mesh.indices.push_back(static_cast<uint32_t>(mesh.vertices.size()));
                        mesh.vertices.push_back(positions[j]);
                        auto vertexNormal = normal;
                        if constexpr (std::is_same_v<Platform, PS1>) {
                            auto const index = polygon.normal_idx[corners[triangle + j]];
                            if (index < block.normals.size()) {
                                auto authored = glm::vec3(block.normals[index]);
                                if (glm::dot(authored, authored) > 0) {
                                    authored = glm::normalize(authored);
                                    vertexNormal = glm::dot(authored, normal) < 0 ? -authored : authored;
                                }
                            }
                        }
                        mesh.normals.push_back(vertexNormal);
                        mesh.uvs.push_back(uv[corners[triangle + j]]);
                        mesh.textures.push_back(textureId);
                    }
                }
            }
        }
        Car::MetaData metadata;
        if (meshes[0].vertices.empty())
            throw std::runtime_error("GEO vehicle is missing its body");
        auto bodyLow = meshes[0].vertices.front(), bodyHigh = bodyLow;
        for (auto const &vertex : meshes[0].vertices) {
            bodyLow = glm::min(bodyLow, vertex);
            bodyHigh = glm::max(bodyHigh, vertex);
        }
        // Match the engine's body-centered vehicle space. GEO part origins
        // are relative to the road, which would put collision/rangefinder
        // origins at tyre height if passed through unchanged.
        auto const bodyOrigin = (bodyLow + bodyHigh) * .5f;
        constexpr std::array names{"High Main Body Part", "High Front Right Wheel Part", "High Front Left Wheel Part",
                                   "High Rear Right Wheel Part", "High Rear Left Wheel Part"};
        for (unsigned i = 0; i < meshes.size(); ++i) {
            auto &mesh = meshes[i];
            if (mesh.vertices.empty())
                throw std::runtime_error("GEO vehicle is missing its body or wheels");
            for (auto &vertex : mesh.vertices)
                vertex -= bodyOrigin;
            glm::vec3 center{};
            if (i) {
                auto low = mesh.vertices.front(), high = low;
                for (auto const &vertex : mesh.vertices) {
                    low = glm::min(low, vertex);
                    high = glm::max(high, vertex);
                }
                center = (low + high) * .5f;
                for (auto &vertex : mesh.vertices)
                    vertex -= center;
            }
            metadata.meshes.emplace_back(names[i], mesh.vertices, mesh.uvs, mesh.textures, mesh.normals, mesh.indices, center);
        }
        return metadata;
    }

    template <typename Platform> std::map<uint32_t, TrackTextureAsset> Loader<Platform>::_ParseTextures(Track const &track) {
        Shared::FshArchive archive;
        ASSERT(archive.Load(track.texturePath), "Failed to load texture archive: " << track.texturePath << " - " << archive.LastError());

        std::map<uint32_t, TrackTextureAsset> textureAssetMap;
        size_t max_width{0}, max_height{0};

        uint32_t texId{0};
        for (auto const &tex : archive.Textures()) {
            // Find the maximum width and height for UV scaling
            max_width = tex.Width() > max_width ? tex.Width() : max_width;
            max_height = tex.Height() > max_height ? tex.Height() : max_height;

            auto pixels = tex.ToRGBA();
            // PC track textures use a colour key. Direct archive decoding must
            // preserve the transparency previously supplied by the BMP loader.
            if (track.nfsVersion == NFSVersion::NFS_2 || track.nfsVersion == NFSVersion::NFS_2_SE) {
                constexpr uint8_t standardTransparencyGreen = 0;
                constexpr uint8_t specialEditionTransparencyGreen = 248;
                uint8_t const keyGreen = track.nfsVersion == NFSVersion::NFS_2_SE
                                             ? specialEditionTransparencyGreen : standardTransparencyGreen;
                for (size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
                    if (pixels[pixel] == 0 && pixels[pixel + 1] == keyGreen && pixels[pixel + 2] == 0)
                        pixels[pixel + 3] = 0;
                }
            }
            textureAssetMap[texId] = TrackTextureAsset(texId, tex.Width(), tex.Height(), std::move(pixels));
            texId++;
        }

        // Now that maximum width/height is known, set the Max U/V for the texture
        for (auto &[id, textureAsset] : textureAssetMap) {
            // Attempt to remove potential for sampling texture from transparent area
            textureAsset.maxU = (static_cast<float>(textureAsset.width) / static_cast<float>(max_width)) - 0.005f;
            textureAsset.maxV = (static_cast<float>(textureAsset.height) / static_cast<float>(max_height)) - 0.005f;
        }

        return textureAssetMap;
    }

    // One might question why a TRK parsing function requires the COL file too. Simples, we need XBID 2 for Texture
    // remapping during ONFS texgen.
    template <typename Platform>
    std::vector<LibOpenNFS::TrackBlock> Loader<Platform>::_ParseTRKModels(TrkFile<Platform> const &trkFile, ColFile<Platform> &colFile,
                                                                          Track const &track) {
        LogInfo("Parsing TRK file into ONFS GL structures");
        std::vector<LibOpenNFS::TrackBlock> trackBlocks;

        // Pull out a shorter reference to the texture table
        auto polyToQfsTexTable = colFile.GetExtraObjectBlock(ExtraBlockID::TEXTURE_BLOCK_ID).polyToQfsTexTable;

        // Parse out TRKBlock data
        for (auto const &superBlock : trkFile.superBlocks) {
            for (auto rawTrackBlock : superBlock.trackBlocks) {
                // Get position all vertices need to be relative to
                glm::vec3 rawTrackBlockCenter = Utils::PointToVec(trkFile.blockReferenceCoords[rawTrackBlock.serialNum]) * TRACK_SCALE_FACTOR;
                std::vector<uint32_t> trackBlockNeighbourIds;

                // Convert the neighbor int16_t's to uint32_t for OFNS trackblock representation
                if (rawTrackBlock.IsBlockPresent(ExtraBlockID::NEIGHBOUR_BLOCK_ID)) {
                    // if the numbers go beyond the track length they start back at 0, and if they drop below 0 they
                    // start back at the track length - 1
                    for (auto &trackBlockNeighbourRaw :
                         rawTrackBlock.GetExtraObjectBlock(ExtraBlockID::NEIGHBOUR_BLOCK_ID).blockNeighbours) {
                        trackBlockNeighbourIds.push_back(trackBlockNeighbourRaw % trkFile.nBlocks);
                    }
                }

                // Count the number of virtual road positions for this trackblock
                uint32_t nVroadPositions = 0;
                uint32_t vroadStartIndex = 0;
                auto collisionBlock = colFile.GetExtraObjectBlock(ExtraBlockID::COLLISION_BLOCK_ID);
                for (uint32_t vroadIdx = 0; vroadIdx < collisionBlock.nCollisionData; ++vroadIdx) {
                    auto vroadEntry = collisionBlock.collisionData[vroadIdx];
                    if (vroadEntry.blockNumber == rawTrackBlock.serialNum) {
                        if (nVroadPositions == 0) {
                            vroadStartIndex = vroadIdx;
                        }
                        ++nVroadPositions;
                    }
                }

                // Build the base OpenNFS trackblock, to hold all of the geometry and virtual road data, lights, sounds
                // etc. for this portion of track
                LibOpenNFS::TrackBlock trackBlock(rawTrackBlock.serialNum, rawTrackBlockCenter, vroadStartIndex, nVroadPositions,
                                                  trackBlockNeighbourIds);

                // Collate all available Structure References, 3 different ID types can store this information, check
                // them all
                std::vector<StructureRefBlock> structureReferences;
                for (auto &structRefBlockId : {ExtraBlockID::STRUCTURE_REF_BLOCK_A_ID, ExtraBlockID::STRUCTURE_REF_BLOCK_B_ID,
                                               ExtraBlockID::STRUCTURE_REF_BLOCK_C_ID}) {
                    if (rawTrackBlock.IsBlockPresent(structRefBlockId)) {
                        auto structureRefBlock = rawTrackBlock.GetExtraObjectBlock(structRefBlockId);
                        structureReferences.insert(structureReferences.end(), structureRefBlock.structureReferences.begin(),
                                                   structureRefBlock.structureReferences.end());
                    }
                }

                // Pull out structures from trackblock if present
                if (rawTrackBlock.IsBlockPresent(ExtraBlockID::STRUCTURE_BLOCK_ID)) {
                    // Check whether there are enough struct references for how many strucutres there are for this
                    // trackblock
                    if (rawTrackBlock.GetExtraObjectBlock(ExtraBlockID::STRUCTURE_BLOCK_ID).nStructures != structureReferences.size()) {
                        LogWarning("Trk block %d is missing %d structure locations!", (int)rawTrackBlock.serialNum,
                                   rawTrackBlock.GetExtraObjectBlock(ExtraBlockID::STRUCTURE_BLOCK_ID).nStructures -
                                       structureReferences.size());
                    }

                    // Shorter reference to structures for trackblock
                    auto structures = rawTrackBlock.GetExtraObjectBlock(ExtraBlockID::STRUCTURE_BLOCK_ID).structures;

                    // Structures
                    for (uint32_t structureIdx = 0;
                         structureIdx < rawTrackBlock.GetExtraObjectBlock(ExtraBlockID::STRUCTURE_BLOCK_ID).nStructures; ++structureIdx) {
                        // Mesh Data
                        std::vector<uint32_t> structureVertexIndices;
                        std::vector<glm::vec2> structureUVs;
                        std::vector<uint32_t> structureTextureIndices;
                        std::vector<glm::vec3> structureVertices;
                        std::vector<glm::vec4> structureShadingData;
                        std::vector<glm::vec3> structureNormals;

                        // Find the structure reference that matches this structure, else use block default
                        glm::ivec3 structureReferenceCoordinates = trkFile.blockReferenceCoords[rawTrackBlock.serialNum];
                        bool refCoordsFound = false;
                        std::vector<AnimKeyframe> animKeyframes;
                        uint16_t animDelay;

                        for (auto &structureReference : structureReferences) {
                            // Only check fixed type structure references
                            if (structureReference.structureRef == structureIdx) {
                                if (structureReference.recType == 1 || structureReference.recType == 4) {
                                    structureReferenceCoordinates = structureReference.refCoordinates;
                                    refCoordsFound = true;
                                    break;
                                }
                                if (structureReference.recType == 3) {
                                    // For now, if animated, use position 0 of animation sequence
                                    structureReferenceCoordinates = structureReference.animKeyframes[0].pt;
                                    refCoordsFound = true;
                                    animKeyframes = structureReference.animKeyframes;
                                    animDelay = structureReference.animDelay;
                                    break;
                                }
                            }
                        }
                        if (!refCoordsFound) {
                            LogWarning("Couldn't find a reference coordinate for Structure %d in TB %d", structureIdx,
                                       rawTrackBlock.serialNum);
                        }
                        for (uint16_t vertIdx = 0; vertIdx < structures[structureIdx].nVerts; ++vertIdx) {
                            structureVertices.emplace_back((256.f * Utils::PointToVec(structures[structureIdx].vertexTable[vertIdx])) *
                                                           TRACK_SCALE_FACTOR);
                            structureShadingData.emplace_back(1.0, 1.0f, 1.0f, 1.0f);
                        }
                        for (uint32_t polyIdx = 0; polyIdx < structures[structureIdx].nPoly; ++polyIdx) {
                            // Remap the COL TextureID's using the COL texture block (XBID2)
                            TEXTURE_BLOCK polygonTexture = polyToQfsTexTable.at(structures[structureIdx].polygonTable[polyIdx].texture);
                            TrackTextureAsset textureAsset = track.trackTextureAssets.at(polygonTexture.texNumber);
                            // Convert the UV's into ONFS space, to enable tiling/mirroring etc based on NFS texture flags
                            auto const transformedUVs = TextureCoordinates(polygonTexture.alignmentData, textureAsset);
                            structureUVs.insert(structureUVs.end(), transformedUVs.begin(), transformedUVs.end());

                            // Calculate the normal, as no provided data
                            glm::vec3 normal =
                                Utils::CalculateQuadNormal(structureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[0]],
                                                           structureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[1]],
                                                           structureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[2]],
                                                           structureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[3]]);

                            // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required
                            // per-vertex.
                            for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                                structureNormals.emplace_back(normal);
                                structureVertexIndices.emplace_back(
                                    structures[structureIdx].polygonTable[polyIdx].vertex[quadToTriVertNumber]);
                                structureTextureIndices.emplace_back(polygonTexture.texNumber);
                            }
                        }

                        auto structureModel = TrackGeometry(structureVertices, structureNormals, structureUVs, structureTextureIndices,
                                                            structureVertexIndices, structureShadingData,
                                                            Utils::PointToVec(structureReferenceCoordinates) * TRACK_SCALE_FACTOR);
                        if (animKeyframes.empty()) {
                            trackBlock.objects.emplace_back(rawTrackBlock.serialNum + structureIdx, EntityType::OBJ_POLY, structureModel,
                                                            0);
                        } else {
                            trackBlock.objects.emplace_back(rawTrackBlock.serialNum + structureIdx, EntityType::OBJ_POLY, structureModel,
                                                            animKeyframes, animDelay, 0);
                            if constexpr (std::is_same_v<Platform, PC>) DecodeAnimation(trackBlock.objects.back());
                        }
                    }
                }

                // Track Mesh Data
                std::vector<uint32_t> trackBlockVertexIndices;
                std::vector<glm::vec2> trackBlockUVs;
                std::vector<uint32_t> trackBlockTextureIndices;
                std::vector<glm::vec3> trackBlockVertices;
                std::vector<glm::vec4> trackBlockShadingData;
                std::vector<glm::vec3> trackBlockNormals;

                // Base Track Geometry
                glm::ivec3 blockRefCoord = {};

                for (int32_t vertIdx = 0; vertIdx < rawTrackBlock.nStickToNextVerts + rawTrackBlock.nHighResVert; vertIdx++) {
                    if (vertIdx < rawTrackBlock.nStickToNextVerts) {
                        // If in last block go get ref coord of first block, else get ref of next block
                        blockRefCoord = (rawTrackBlock.serialNum == track.nBlocks - 1)
                                            ? trkFile.blockReferenceCoords[0]
                                            : trkFile.blockReferenceCoords[rawTrackBlock.serialNum + 1];
                    } else {
                        blockRefCoord = trkFile.blockReferenceCoords[rawTrackBlock.serialNum];
                    }

                    trackBlockVertices.emplace_back(
                        (Utils::PointToVec(blockRefCoord) + (256.f * Utils::PointToVec(rawTrackBlock.vertexTable[vertIdx]))) *
                        TRACK_SCALE_FACTOR);
                    trackBlockShadingData.emplace_back(1.f, 1.f, 1.f, 1.f);
                }
                for (int32_t polyIdx = (rawTrackBlock.nLowResPoly + rawTrackBlock.nMedResPoly);
                     polyIdx < (rawTrackBlock.nLowResPoly + rawTrackBlock.nMedResPoly + rawTrackBlock.nHighResPoly); ++polyIdx) {
                    // Remap the COL TextureID's using the COL texture block (XBID2)
                    TEXTURE_BLOCK polygonTexture = polyToQfsTexTable.at(rawTrackBlock.polygonTable[polyIdx].texture);
                    TrackTextureAsset textureAsset = track.trackTextureAssets.at(polygonTexture.texNumber);
                    // Convert the UV's into ONFS space, to enable tiling/mirroring etc based on NFS texture flags
                    auto const transformedUVs = TextureCoordinates(polygonTexture.alignmentData, textureAsset);
                    trackBlockUVs.insert(trackBlockUVs.end(), transformedUVs.begin(), transformedUVs.end());
                    // Calculate the normal, as no provided data
                    glm::vec3 normal = Utils::CalculateQuadNormal(trackBlockVertices[rawTrackBlock.polygonTable[polyIdx].vertex[0]],
                                                                  trackBlockVertices[rawTrackBlock.polygonTable[polyIdx].vertex[1]],
                                                                  trackBlockVertices[rawTrackBlock.polygonTable[polyIdx].vertex[2]],
                                                                  trackBlockVertices[rawTrackBlock.polygonTable[polyIdx].vertex[3]]);

                    // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required per-vertex.
                    for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                        trackBlockNormals.emplace_back(normal);
                        trackBlockVertexIndices.emplace_back(rawTrackBlock.polygonTable[polyIdx].vertex[quadToTriVertNumber]);
                        trackBlockTextureIndices.emplace_back(polygonTexture.texNumber);
                    }
                }

                TrackGeometry trackBlockModel(trackBlockVertices, trackBlockNormals, trackBlockUVs, trackBlockTextureIndices,
                                              trackBlockVertexIndices, trackBlockShadingData, glm::vec3());
                trackBlock.track.emplace_back(rawTrackBlock.serialNum, EntityType::ROAD, trackBlockModel, 0);

                // Add the parsed ONFS trackblock to the list of trackblocks
                trackBlocks.push_back(trackBlock);
            }
        }
        return trackBlocks;
    }

    template <typename Platform> std::vector<TrackVRoad> Loader<Platform>::_ParseVirtualRoad(ColFile<Platform> &colFile) {
        std::vector<TrackVRoad> virtualRoad;

        if (!colFile.IsBlockPresent(ExtraBlockID::COLLISION_BLOCK_ID)) {
            LogWarning("Col file is missing virtual road data");
            return virtualRoad;
        }

        for (auto &vroadEntry : colFile.GetExtraObjectBlock(ExtraBlockID::COLLISION_BLOCK_ID).collisionData) {
            // Transform NFS2 coords into ONFS 3d space
            glm::vec3 vroadCenter = Utils::PointToVec(vroadEntry.trackPosition) * TRACK_SCALE_FACTOR;
            vroadCenter.y += 0.2f;

            // Signed-byte directions are dimensionless, unlike world positions.
            // Apply the coordinate reflection without shrinking the basis by
            // the track's world-unit scale (also used for lateral grid offsets).
            constexpr float directionDivisor = 128.f;
            constexpr glm::vec3 axisReflection(-1.f, 1.f, 1.f);
            glm::vec3 const right = glm::vec3(vroadEntry.rightVec) * axisReflection / directionDivisor;
            glm::vec3 const forward = glm::vec3(vroadEntry.fwdVec) * axisReflection / directionDivisor;
            glm::vec3 const normal = glm::vec3(vroadEntry.vertVec) * axisReflection / directionDivisor;

            // Border distances multiply the raw byte direction and have twice
            // the position unit. Keep these offsets relative to the original
            // reference line, which may lie near either edge of the road.
            glm::vec3 const scaledRight = glm::vec3(vroadEntry.rightVec) * TRACK_SCALE_FACTOR;
            glm::vec3 const leftWall = static_cast<float>(vroadEntry.leftBorder) * scaledRight * 2.f;
            glm::vec3 const rightWall = static_cast<float>(vroadEntry.rightBorder) * scaledRight * 2.f;

            // The generic race spawner expects a safe lateral reset offset.
            // Use the road midpoint until the original postCrashPosition
            // encoding is supported; the raw reference line can run through
            // roadside scenery (for example, the SE tr00 start area).
            glm::vec3 const respawnOffset = (rightWall - leftWall) * 0.5f;
            virtualRoad.emplace_back(vroadCenter, respawnOffset, normal, forward, right, leftWall, rightWall, vroadEntry.unknown2);
            // NFS2's PC-layout tracks (including NFS2 PS1) can put the line
            // against scenery. NFS3 PS1 has an authored line in wider bounds.
            if constexpr (std::is_same_v<Platform, PC>) virtualRoad.back().drivingLineOffset = respawnOffset;
        }

        return virtualRoad;
    }

    template class Loader<PC>;

    template <typename Platform>
    std::vector<TrackEntity> Loader<Platform>::_ParseCOLModels(ColFile<Platform> &colFile, Track const &track) {
        LogInfo("Parsing COL file into ONFS GL structures");
        std::vector<TrackEntity> colEntities;

        // Shorter reference to structures and texture table
        auto structures = colFile.GetExtraObjectBlock(ExtraBlockID::STRUCTURE_BLOCK_ID).structures;
        auto polyToQfsTexTable = colFile.GetExtraObjectBlock(ExtraBlockID::TEXTURE_BLOCK_ID).polyToQfsTexTable;

        // Instantiate each placement: meshes can be reused or left unreferenced.
        std::vector<StructureRefBlock> references;
        for (auto id : {STRUCTURE_REF_BLOCK_A_ID, STRUCTURE_REF_BLOCK_B_ID, STRUCTURE_REF_BLOCK_C_ID}) {
            if (!colFile.IsBlockPresent(id)) continue;
            auto const block = colFile.GetExtraObjectBlock(id);
            references.insert(references.end(), block.structureReferences.begin(), block.structureReferences.end());
        }
        for (uint32_t placement = 0; placement < references.size(); ++placement) {
            auto const &reference = references[placement];
            uint32_t const structureIdx = reference.structureRef;
            if (structureIdx >= structures.size() ||
                (reference.recType != 1 && reference.recType != 3 && reference.recType != 4)) continue;
            if (reference.recType == 3 && reference.animKeyframes.empty()) continue;
            std::vector<uint32_t> globalStructureVertexIndices;
            std::vector<glm::vec2> globalStructureUVs;
            std::vector<uint32_t> globalStructureTextureIndices;
            std::vector<glm::vec3> globalStructureVertices;
            std::vector<glm::vec4> globalStructureShadingData;
            std::vector<glm::vec3> globalStructureNormals;

            bool const animated = reference.recType == 3;
            glm::ivec3 const structureReferenceCoordinates = animated ? reference.animKeyframes.front().pt : reference.refCoordinates;
            auto const &animKeyframes = reference.animKeyframes;
            uint16_t const animDelay = animated ? reference.animDelay : 0;
            for (uint16_t vertIdx = 0; vertIdx < structures[structureIdx].nVerts; ++vertIdx) {
                globalStructureVertices.emplace_back((256.f * Utils::PointToVec(structures[structureIdx].vertexTable[vertIdx])) *
                                                     TRACK_SCALE_FACTOR);
                globalStructureShadingData.emplace_back(1.0, 1.0f, 1.0f, 1.0f);
            }

            for (uint32_t polyIdx = 0; polyIdx < structures[structureIdx].nPoly; ++polyIdx) {
                // Remap the COL TextureID's using the COL texture block (XBID2)
                TEXTURE_BLOCK polygonTexture = polyToQfsTexTable.at(structures[structureIdx].polygonTable[polyIdx].texture);
                TrackTextureAsset textureAsset = track.trackTextureAssets.at(polygonTexture.texNumber);
                // Calculate the normal, as no provided data
                glm::vec3 normal =
                    Utils::CalculateQuadNormal(globalStructureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[0]],
                                               globalStructureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[1]],
                                               globalStructureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[2]],
                                               globalStructureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[3]]);

                auto const transformedUVs = TextureCoordinates(polygonTexture.alignmentData, textureAsset);
                globalStructureUVs.insert(globalStructureUVs.end(), transformedUVs.begin(), transformedUVs.end());

                // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required per-vertex.
                for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                    globalStructureNormals.push_back(normal);
                    globalStructureVertexIndices.push_back(structures[structureIdx].polygonTable[polyIdx].vertex[quadToTriVertNumber]);
                    globalStructureTextureIndices.push_back(polygonTexture.texNumber);
                }
            }

            glm::vec3 position = Utils::PointToVec(structureReferenceCoordinates) * TRACK_SCALE_FACTOR;
            TrackGeometry globalStructureModel(globalStructureVertices, globalStructureNormals, globalStructureUVs,
                                               globalStructureTextureIndices, globalStructureVertexIndices, globalStructureShadingData,
                                               position);
            if (animKeyframes.empty()) {
                colEntities.emplace_back(placement, EntityType::GLOBAL, globalStructureModel, 0);
            } else {
                colEntities.emplace_back(placement, EntityType::GLOBAL, globalStructureModel, animKeyframes, animDelay, 0);
                if constexpr (std::is_same_v<Platform, PC>) DecodeAnimation(colEntities.back());
            }
        }

        return colEntities;
    }
    template class Loader<PS1>;

} // namespace LibOpenNFS::NFS2
