#include "TextureAnimation.h"
#include "NFS3Loader.h"
#include "CollisionData.h"
#include <Shared/CarLights.h>
#include <Shared/TrackMaterials.h>

#include <Common/Logging.h>
#include <Common/Utils.h>
#include <Entities/TrackEntity.h>
#include <Entities/TrackGeometry.h>
#include <Entities/TrackSound.h>
#include <Shared/FSH/FshArchive.h>
#include <Shared/CARP/PhysicsData.h>

#include <filesystem>
#include <fstream>
#include <cmath>

namespace LibOpenNFS::NFS3 {
    Car Loader::LoadCar(std::string const &carBasePath, std::string const &carOutPath) {
        LogInfo("Loading NFS3 car from %s into %s", carBasePath.c_str(), carOutPath.c_str());

        std::filesystem::path p(carBasePath);
        std::string carName = p.filename().string();

        std::stringstream vivPath, fcePath, fedataPath, carpPath;
        vivPath << carBasePath << "/car.viv";
        fcePath << carOutPath << "/car.fce";
        fedataPath << carOutPath << "/fedata.eng";
        carpPath << carOutPath << "/carp.txt";

        Shared::VivArchive vivFile;
        FceFile fceFile;
        FedataFile fedataFile;
        Shared::CarpFile carpFile;

        Car::PhysicsData carPhysicsData;

        if (std::filesystem::exists(fcePath.str()) && std::filesystem::exists(fedataPath.str()) && std::filesystem::exists(carpPath.str())) {
            LogInfo("VIV has already been extracted to %s, skipping", carOutPath.c_str());
        } else {
            ASSERT(Shared::VivArchive::Load(vivPath.str(), vivFile), "Could not open VIV file: " << vivPath.str());
            ASSERT(Shared::VivArchive::Extract(carOutPath, vivFile),
                   "Could not extract VIV file: " << vivPath.str() << "to: " << carOutPath);
        }
        ASSERT(FceFile::Load(fcePath.str(), fceFile), "Could not load FCE file: " << fcePath.str());
        if (!FedataFile::Load(fedataPath.str(), fedataFile)) {
            LogWarning("Could not load FeData file: %s", fedataPath.str().c_str());
        }
        if (Shared::CarpFile::Load(carpPath.str(), carpFile)) {
            carPhysicsData = _ParsePhysicsData(carpFile);
        } else {
            LogWarning("Could not load carp.txt file: %s", carpPath.str().c_str());
        }

        Car::MetaData carData = _ParseAssetData(fceFile, fedataFile);
        Shared::FshArchive dashboard;
        if (std::filesystem::exists(carOutPath + "/dash.qfs") && dashboard.Load(carOutPath + "/dash.qfs")) {
            if (auto const *image = dashboard.GetTexture("0000")) {
                auto cockpit = std::make_shared<Car::MetaData::Cockpit>();
                cockpit->width = image->Width();
                cockpit->height = image->Height();
                cockpit->rgba = image->ToRGBA();
                carData.cockpit = std::move(cockpit);
            }
        }

        return Car(carData, NFSVersion::NFS_3, carName, carPhysicsData);
    }

    Track Loader::LoadTrack(std::string const &trackBasePath, Shared::TrackConditions conditions, RaceIntroContext intro) {
        LogInfo("Loading Track located at %s", trackBasePath.c_str());
        std::filesystem::path p(trackBasePath);
        std::string trackName = p.filename().string();
        std::string frdPath, colPath, canPath, hrzPath, binPath;
        std::string strip = "k0", trackNameStripped = trackName;
        size_t pos = trackName.find(strip);
        if (pos != std::string::npos) {
            trackNameStripped.replace(pos, strip.size(), "");
        }
        Track track(NFSVersion::NFS_3, trackNameStripped, trackBasePath, trackName);
        track.conditions = conditions;
        auto const conditionSuffix = Shared::TrackConditionSuffix(conditions.night, conditions.weather);

        frdPath = trackBasePath + "/" + trackNameStripped + ".frd";
        colPath = trackBasePath + "/" + trackNameStripped + ".col";
        auto const introSlot = SelectRaceIntro(intro);
        canPath = trackBasePath + "/" + trackNameStripped + std::string(CameraSlotSuffixes[introSlot]);
        LogInfo("Selected race intro camera %s (slot %u)", canPath.c_str(), introSlot);
        hrzPath = trackBasePath + "/3" + trackNameStripped + conditionSuffix + ".hrz";
        binPath = trackBasePath + "/speedsf.bin";

        FrdFile frdFile;
        ColFile colFile;
        Shared::CanFile canFile;
        SpeedsFile speedFile;

        // Load FRD file to get track block specific data
        ASSERT(FrdFile::Load(frdPath, frdFile), "Could not load FRD file: " << frdPath);
        // Load Catalogue file to get global (non trkblock specific) data
        ASSERT(ColFile::Load(colPath, colFile), "Could not load COL file: " << colPath);
        // Load camera intro/outro animation data
        ASSERT(Shared::CanFile::Load(canPath, canFile), "Could not load CAN file (camera animation): " << canPath);
        // Load HRZ Data
        track.sky = std::make_shared<Shared::TrackSky>(Shared::LoadNFS3Sky(track.texturePath,trackBasePath+"/sky.fsh",hrzPath,conditions));
        // Load AI speed data
        ASSERT(SpeedsFile::Load(binPath, speedFile), "Could not load speedsf.bin file (AI vroad speeds:" << binPath);

        track.nBlocks = frdFile.nBlocks;
        track.cameraAnimation = canFile.animPoints;
        track.cameraAnimationTicksPerFrame = canFile.ticksPerFrame;
        // 00426680 selects slot 1 when a forward-race participant finishes.
        Shared::CanFile finishCamera;
        auto const finishPath = trackBasePath + "/" + trackNameStripped + "01.can";
        if (Shared::CanFile::Load(finishPath, finishCamera)) {
            track.finishCameraAnimation = std::move(finishCamera.animPoints);
            track.finishCameraAnimationTicksPerFrame = finishCamera.ticksPerFrame;
        } else LogWarning("Race finish camera unavailable: %s", finishPath.c_str());
        track.trackTextureAssets = _ParseTextures(frdFile, track);
        track.trackBlocks = _ParseFRDModels(frdFile, track);
        track.globalObjects = _ParseCOLModels(colFile, track, frdFile.textureBlocks);
        track.virtualRoad = _ParseVirtualRoad(colFile);

        auto collision = std::make_shared<CollisionData>();
        collision->virtualRoad = colFile.vroad;
        std::ifstream heights(trackBasePath + "/simhts.dat", std::ios::binary | std::ios::ate);
        if (heights) {
            auto const length = static_cast<std::streamoff>(heights.tellg());
            ASSERT(length >= 0 && length % sizeof(float) == 0, "Malformed NFS3 simhts.dat");
            collision->ceilingHeights.resize(static_cast<std::size_t>(length) / sizeof(float));
            heights.seekg(0);
            heights.read(reinterpret_cast<char *>(collision->ceilingHeights.data()), length);
            ASSERT(heights.good(), "Could not read NFS3 simhts.dat");
            for (float height : collision->ceilingHeights)
                ASSERT(std::isfinite(height), "Nonfinite NFS3 ceiling height");
        }
        collision->objectMeshes = colFile.struct3D;
        collision->objects = colFile.object;
        collision->extraObjects = colFile.object2;
        collision->blockObjects = frdFile.extraObjectBlocks;
        collision->blocks.reserve(frdFile.trackBlocks.size());
        for (std::size_t i = 0; i < frdFile.trackBlocks.size(); ++i) {
            auto const &source = frdFile.trackBlocks[i];
            CollisionBlock block;
            block.vertices = source.vert;
            block.positions = source.posData;
            block.polygonRoad = source.polyData;
            block.roadFrames = source.vroadData;
            block.objectReferences = source.xobj;
            block.polygons = frdFile.polygonBlocks.at(i).poly;
            std::copy(std::begin(source.nbdData), std::end(source.nbdData), block.neighbours.begin());
            block.firstPosition = source.nStartPos;
            collision->blocks.push_back(std::move(block));
            collision->polygonObjects.push_back(frdFile.polygonBlocks.at(i).obj);
        }
        for (auto const &source : collision->virtualRoad) {
            RoadEnvironment row;
            row.fixedPosition = {source.refPt.x, source.refPt.y, source.refPt.z};
            row.position = glm::vec3(source.refPt) / 65536.f;
            row.quantizedRight = {source.right.x, source.right.y, source.right.z};
            row.quantizedForward = {source.forward.x, source.forward.y, source.forward.z};
            row.right = glm::vec3(source.right) / 128.f;
            row.forward = glm::vec3(source.forward) / 128.f;
            auto const flags = static_cast<std::uint8_t>(source.unknown >> 16);
            unsigned const left = flags >> 4, right = flags & 15;
            row.leftCovered = (left ? left : right) == 2;
            row.rightCovered = (right ? right : left) == 2;
            track.environmentRoad.push_back(row);
        }
        track.nfs3Collision = std::move(collision);

        LogInfo("Track loaded successfully");

        return track;
    }

    FedataFile Loader::LoadCarMenuData(std::string const &carBasePath, std::string const &carOutPath) {
        LogInfo("Loading NFS3 car menu data from %s into %s", carBasePath.c_str(), carOutPath.c_str());

        std::filesystem::path p(carBasePath);
        std::string carName = p.filename().string();
        std::string const fedataFileName = "fedata.eng";
        std::stringstream vivPath, fcePath, fedataPath, carpPath;
        vivPath << carBasePath << "/car.viv";
        fedataPath << carOutPath << "/" << fedataFileName;

        Shared::VivArchive vivFile;
        FedataFile fedataFile;

        if (std::filesystem::exists(fedataPath.str())) {
            LogInfo("Fedata file has already been extracted to %s, skipping", carOutPath.c_str());
        } else {
            ASSERT(Shared::VivArchive::Load(vivPath.str(), vivFile), "Could not open VIV file: " << vivPath.str());
            ASSERT(Shared::VivArchive::ExtractFile(carOutPath, vivFile, fedataFileName),
                   "Could not extract fedata file from VIV file: " << vivPath.str() << "to: " << carOutPath);
        }
        if (!FedataFile::Load(fedataPath.str(), fedataFile)) {
            LogWarning("Could not load FeData file: %s", fedataPath.str().c_str());
        }

        return fedataFile;
    }

    TextFile Loader::LoadMenuText(std::string const &textBasePath) {
        std::stringstream textPath;
        std::string const textFileName = "text.eng";
        textPath << textBasePath << "/" << textFileName;

        TextFile textFile;
        if (!TextFile::Load(textPath.str(), textFile)) {
            LogWarning("Could not load Text file: %s", textPath.str().c_str());
        }

        return textFile;
    }

    LibOpenNFS::Shared::FshTexture Loader::LoadTrackPreviewImage(std::string const &artBasePath, std::string const &trackId) {
        std::stringstream archivePath;
        archivePath << artBasePath << "/slides/t" << trackId.back() << "_00.qfs";

        LibOpenNFS::Shared::FshArchive archive;
        ASSERT(archive.Load(archivePath.str()), "Failed to load track preview image archive: " << archivePath.str() << " - " << archive.LastError());

        return archive.GetTexture(0);
    }

    Car::MetaData Loader::_ParseAssetData(FceFile const &fceFile, FedataFile const &fedataFile) {
        LogInfo("Parsing FCE File into ONFS Structures");

        Car::MetaData carMetadata;
        carMetadata.nfs3ModelHalfSize = fceFile.modelHalfSize;

        // Go get car metadata from FEDATA
        carMetadata.name = fedataFile.carName;

        // Grab colours
        for (uint8_t colourIdx = 0; colourIdx < fceFile.nPriColours; ++colourIdx) {
            auto [Hp, Sp, Bp, Tp] = fceFile.primaryColours[colourIdx];
            auto [Hs, Ss, Bs, Ts] = fceFile.secondaryColours[colourIdx];
            Car::Colour originalPrimaryColour(fedataFile.primaryColourNames[colourIdx], TextureUtils::HSLToRGB(glm::vec4(Hp, Sp, Bp, Tp)),
                                              TextureUtils::HSLToRGB(glm::vec4(Hs, Ss, Bs, Ts)));
            carMetadata.colours.emplace_back(originalPrimaryColour);
        }

        for (uint32_t dummyIdx = 0; dummyIdx < fceFile.nDummies; ++dummyIdx) {
            Car::Dummy dummy(fceFile.dummyNames[dummyIdx], fceFile.dummyCoords[dummyIdx] * CAR_SCALE_FACTOR);
            Shared::ReadFceLamp(carMetadata.lamps, dummy.name, dummy.position);
            carMetadata.dummies.emplace_back(dummy);
        }

        for (uint32_t partIdx = 0; partIdx < fceFile.nParts; ++partIdx) {
            std::vector<uint32_t> indices;
            std::vector<uint32_t> polygonFlags;
            std::vector<glm::vec3> vertices;
            std::vector<glm::vec3> normals;
            std::vector<glm::vec2> uvs;

            std::string part_name(fceFile.partNames[partIdx]);
            glm::vec3 center{fceFile.partCoords[partIdx] * CAR_SCALE_FACTOR};
            FceFile::CarPart const &part{fceFile.carParts[partIdx]};

            for (uint32_t vert_Idx = 0; vert_Idx < fceFile.partNumVertices[partIdx]; ++vert_Idx) {
                vertices.emplace_back(part.vertices[vert_Idx] * CAR_SCALE_FACTOR);
            }
            for (uint32_t normal_Idx = 0; normal_Idx < fceFile.partNumVertices[partIdx]; ++normal_Idx) {
                normals.emplace_back(part.normals[normal_Idx] * CAR_SCALE_FACTOR);
            }
            for (uint32_t tri_Idx = 0; tri_Idx < fceFile.partNumTriangles[partIdx]; ++tri_Idx) {
                polygonFlags.emplace_back(part.triangles[tri_Idx].polygonFlags);
                polygonFlags.emplace_back(part.triangles[tri_Idx].polygonFlags);
                polygonFlags.emplace_back(part.triangles[tri_Idx].polygonFlags);
                indices.emplace_back(part.triangles[tri_Idx].vertex[0]);
                indices.emplace_back(part.triangles[tri_Idx].vertex[1]);
                indices.emplace_back(part.triangles[tri_Idx].vertex[2]);
                uvs.emplace_back(part.triangles[tri_Idx].uvTable[0], 1.0f - part.triangles[tri_Idx].uvTable[3]);
                uvs.emplace_back(part.triangles[tri_Idx].uvTable[1], 1.0f - part.triangles[tri_Idx].uvTable[4]);
                uvs.emplace_back(part.triangles[tri_Idx].uvTable[2], 1.0f - part.triangles[tri_Idx].uvTable[5]);
            }
            carMetadata.meshes.emplace_back(part_name, vertices, uvs, normals, indices, polygonFlags, center);
        }

        return carMetadata;
    }

    Car::PhysicsData Loader::_ParsePhysicsData(Shared::CarpFile const &carpFile) {
        auto data = Shared::ToPhysicsData(carpFile);
        data.torqueCurveRpmStep = 256.f;
        return data;
    }

    std::map<uint32_t, TrackTextureAsset> Loader::_ParseTextures(FrdFile const &frdFile, Track const &track) {
        Shared::FshArchive archive;
        ASSERT(archive.Load(track.texturePath), "Failed to load texture archive: " << track.texturePath << " - " << archive.LastError());

        std::map<uint32_t, TrackTextureAsset> textureAssetMap;
        size_t max_width{0}, max_height{0};

        // Load QFS texture information into ONFS texture objects
        for (auto &frdTexBlock : frdFile.textureBlocks) {
            // Some TexBlocks don't appear to be genuine, though their QfsIndex seems sane. Skip over them, as their
            // height is disproportionate to the rest (approaching UINT16_MAX vs <= 256). This upsets Texture Array
            // scaling.
            if (frdTexBlock.unknown1 == 0xFF000000 && frdTexBlock.unknown2 == 0xFF000000 ||
                frdTexBlock.qfsIndex >= archive.TextureCount()) {
                LogWarning("Skipping FRD Texture Block with QFS Index: %d as corrupted. Width: %u, Num QFS Textures: %u",
                           frdTexBlock.qfsIndex, frdTexBlock.width, frdTexBlock.qfsIndex, archive.TextureCount());
                continue;
            }

            // Find the maximum width and height, so we can avoid overestimating with blanket values (256x256) and
            // thereby scale UV's unnecessarily
            max_width = frdTexBlock.width > max_width ? frdTexBlock.width : max_width;
            max_height = frdTexBlock.height > max_height ? frdTexBlock.height : max_height;

            if (frdTexBlock.isLane) {
                // Lane textures come from a separate sfx archive - use legacy file path for now
                std::stringstream fileReference, alphaFileReference;
                fileReference << "../resources/sfx/" << std::setfill('0') << std::setw(4) << frdTexBlock.qfsIndex + 9 << ".BMP";
                alphaFileReference << "../resources/sfx/" << std::setfill('0') << std::setw(4) << frdTexBlock.qfsIndex + 9 << "-a.BMP";
                textureAssetMap[frdTexBlock.qfsIndex] = TrackTextureAsset(frdTexBlock.qfsIndex, frdTexBlock.width, frdTexBlock.height,
                                                                          fileReference.str(), alphaFileReference.str());
            } else {
                // Get pixel data directly from FSH archive
                auto const &fshTexture = archive.GetTexture(frdTexBlock.qfsIndex);
                textureAssetMap[frdTexBlock.qfsIndex] =
                    TrackTextureAsset(frdTexBlock.qfsIndex, frdTexBlock.width, frdTexBlock.height, fshTexture.ToRGBA());
                for (auto const &text : fshTexture.TextAttachments())
                    if (text.find("<additive>") != std::string::npos)
                        textureAssetMap[frdTexBlock.qfsIndex].blend = TrackBlend::Additive;
            }
        }

        // Now that maximum width/height is known, set the Max U/V for the texture
        for (auto &[id, textureAsset] : textureAssetMap) {
            // Attempt to remove potential for sampling texture from transparent area
            textureAsset.maxU = (static_cast<float>(textureAsset.width) / static_cast<float>(max_width)) - 0.005f;
            textureAsset.maxV = (static_cast<float>(textureAsset.height) / static_cast<float>(max_height)) - 0.005f;
        }

        return textureAssetMap;
    }

    std::vector<TrackBlock> Loader::_ParseFRDModels(FrdFile const &frdFile, Track const &track) {
        LogInfo("Parsing TRK file into ONFS GL structures");
        std::vector<TrackBlock> trackBlocks;
        trackBlocks.reserve(frdFile.nBlocks);

        /* TRKBLOCKS - BASE TRACK GEOMETRY */
        for (uint32_t trackblockIdx = 0; trackblockIdx < frdFile.nBlocks; ++trackblockIdx) {
            // Get Verts from Trk block, indices from associated polygon block
            TrkBlock rawTrackBlock{frdFile.trackBlocks[trackblockIdx]};
            PolyBlock trackPolygonBlock{frdFile.polygonBlocks[trackblockIdx]};

            glm::vec3 rawTrackBlockCenter{rawTrackBlock.ptCentre * TRACK_SCALE_FACTOR};
            std::vector<uint32_t> trackBlockNeighbourIds;
            std::vector<glm::vec3> trackBlockVerts;
            std::vector<glm::vec4> trackBlockShadingData;

            // Get neighbouring block IDs
            for (auto &[blk, unknown] : rawTrackBlock.nbdData) {
                if (blk == -1) {
                    break;
                }
                trackBlockNeighbourIds.emplace_back(blk);
            }

            // Build the base OpenNFS trackblock, to hold all the geometry and virtual road data, lights, sounds etc.
            // for this portion of track
            TrackBlock trackBlock(trackblockIdx, rawTrackBlockCenter, rawTrackBlock.nStartPos, rawTrackBlock.nPositions,
                                  trackBlockNeighbourIds);

            // Light and sound sources
            for (uint32_t lightNum = 0; lightNum < rawTrackBlock.nLightsrc; ++lightNum) {
                glm::vec3 lightCenter{Utils::FixedToFloat(rawTrackBlock.lightsrc[lightNum].refpoint) * TRACK_SCALE_FACTOR};
                trackBlock.lights.emplace_back(lightNum, lightCenter, rawTrackBlock.lightsrc[lightNum].type);
            }
            for (uint32_t soundNum = 0; soundNum < rawTrackBlock.nSoundsrc; ++soundNum) {
                glm::vec3 soundCenter{Utils::FixedToFloat(rawTrackBlock.soundsrc[soundNum].refpoint) * TRACK_SCALE_FACTOR};
                trackBlock.sounds.emplace_back(soundNum, soundCenter, rawTrackBlock.soundsrc[soundNum].type,
                                               rawTrackBlock.soundsrc[soundNum].refpoint);
            }

            // Get Trackblock roadVertices and per-vertex shading data
            for (uint32_t vertIdx = 0; vertIdx < rawTrackBlock.nObjectVert; ++vertIdx) {
                trackBlockVerts.emplace_back((rawTrackBlock.vert[vertIdx] * TRACK_SCALE_FACTOR) - rawTrackBlockCenter);
                trackBlockShadingData.emplace_back(TextureUtils::ShadingDataToVec4(Shared::ApplyNFS3Ambient(rawTrackBlock.vertShading[vertIdx], track.sky->lighting)));
            }

            // 4 OBJ Poly blocks
            for (uint32_t j = 0; j < 4; ++j) {
                ObjectPolyBlock polygonBlock{trackPolygonBlock.obj[j]};

                if (polygonBlock.n1 > 0) {
                    // Iterate through objects in objpoly block up to num objects
                    for (uint32_t objectIdx = 0; objectIdx < polygonBlock.nobj; ++objectIdx) {
                        // Mesh Data
                        std::vector<uint32_t> vertexIndices;
                        std::vector<uint32_t> textureIndices;
                        std::vector<glm::vec2> uvs;
                        std::vector<glm::vec3> normals;
                        uint32_t accumulatedObjectFlags{0u};

                        // Get Polygons in object
                        std::vector<PolygonData> objectPolygons{polygonBlock.poly[objectIdx]};

                        for (uint32_t polyIdx = 0; polyIdx < polygonBlock.numpoly[objectIdx]; ++polyIdx) {
                            // Texture for this polygon and it's loaded OpenGL equivalent
                            TexBlock polygonTexture{frdFile.textureBlocks[objectPolygons[polyIdx].textureId]};
                            // Convert the UV's into ONFS space, to enable tiling/mirroring etc based on NFS texture
                            // flags
                            TrackTextureAsset trackTextureAsset{track.trackTextureAssets.at(polygonTexture.qfsIndex)};
                            std::vector<glm::vec2> transformedUVs{trackTextureAsset.ScaleUVs(polygonTexture.GetUVs(), false, false)};
                            uvs.insert(uvs.end(), transformedUVs.begin(), transformedUVs.end());

                            // Calculate the normal, as the provided data is a little suspect
                            glm::vec3 normal{Utils::CalculateQuadNormal(rawTrackBlock.vert[objectPolygons[polyIdx].vertex[0]],
                                                                        rawTrackBlock.vert[objectPolygons[polyIdx].vertex[1]],
                                                                        rawTrackBlock.vert[objectPolygons[polyIdx].vertex[2]],
                                                                        rawTrackBlock.vert[objectPolygons[polyIdx].vertex[3]])};

                            // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required
                            // per-vertex.
                            for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                                normals.emplace_back(normal);
                                vertexIndices.emplace_back(objectPolygons[polyIdx].vertex[quadToTriVertNumber]);
                                textureIndices.emplace_back(polygonTexture.qfsIndex);
                            }

                            accumulatedObjectFlags |= objectPolygons[polyIdx].flags;
                        }
                        TrackGeometry trackBlockModel(trackBlockVerts, normals, uvs, textureIndices, vertexIndices, trackBlockShadingData,
                                                      rawTrackBlockCenter);
                        DecodeTextureAnimations(trackBlockModel, objectPolygons, frdFile, track.trackTextureAssets);
                        trackBlock.objects.emplace_back((j + 1) * (objectIdx + 1), EntityType::OBJ_POLY, trackBlockModel,
                                                        accumulatedObjectFlags);
                    }
                }
            }

            /* XOBJS - EXTRA OBJECTS */
            constexpr uint32_t ObjectGroupsPerTrackBlock = 4;
            uint32_t const firstObjectGroup = trackblockIdx * ObjectGroupsPerTrackBlock;
            // The FRD has four groups per block plus one shared trailing group.
            // Reading five for every block also imported the next block's first
            // group, creating coincident scenery and independent prop bodies.
            auto const endObjectGroup = trackblockIdx + 1 == frdFile.nBlocks ? frdFile.extraObjectBlocks.size() :
                                        firstObjectGroup + ObjectGroupsPerTrackBlock;
            for (uint32_t l = firstObjectGroup; l < endObjectGroup; ++l) {
                for (uint32_t j = 0; j < frdFile.extraObjectBlocks.at(l).nobj; ++j) {
                    // Mesh Data
                    std::vector<glm::vec3> extraObjectVerts;
                    std::vector<glm::vec4> extraObjectShadingData;
                    std::vector<uint32_t> vertexIndices;
                    std::vector<uint32_t> textureIndices;
                    std::vector<glm::vec2> uvs;
                    std::vector<glm::vec3> normals;
                    uint32_t accumulatedObjectFlags{0u};

                    // Get the Extra object data for this trackblock object from the global xobj table
                    ExtraObjectData extraObjectData{frdFile.extraObjectBlocks[l].obj[j]};

                    for (uint32_t vertIdx = 0; vertIdx < extraObjectData.nVertices; vertIdx++) {
                        extraObjectVerts.emplace_back(extraObjectData.vert[vertIdx] * TRACK_SCALE_FACTOR);
                        extraObjectShadingData.emplace_back(TextureUtils::ShadingDataToVec4(Shared::ApplyNFS3Ambient(extraObjectData.vertShading[vertIdx], track.sky->lighting)));
                    }

                    for (uint32_t k = 0; k < extraObjectData.nPolygons; k++) {
                        TexBlock blockTexture{frdFile.textureBlocks[extraObjectData.polyData[k].textureId]};
                        TrackTextureAsset trackTextureAsset{track.trackTextureAssets.at(blockTexture.qfsIndex)};
                        std::vector<glm::vec2> transformedUVs{trackTextureAsset.ScaleUVs(blockTexture.GetUVs(), true, false)};
                        uvs.insert(uvs.end(), transformedUVs.begin(), transformedUVs.end());

                        glm::vec3 normal = Utils::CalculateQuadNormal(extraObjectVerts[extraObjectData.polyData[k].vertex[0]],
                                                                      extraObjectVerts[extraObjectData.polyData[k].vertex[1]],
                                                                      extraObjectVerts[extraObjectData.polyData[k].vertex[2]],
                                                                      extraObjectVerts[extraObjectData.polyData[k].vertex[3]]);

                        // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required
                        // per-vertex.
                        for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                            normals.emplace_back(normal);
                            vertexIndices.emplace_back(extraObjectData.polyData[k].vertex[quadToTriVertNumber]);
                            textureIndices.emplace_back(blockTexture.qfsIndex);
                        }

                        accumulatedObjectFlags |= extraObjectData.polyData[k].flags;
                    }
                    glm::vec3 extraObjectCenter{extraObjectData.ptRef * TRACK_SCALE_FACTOR};
                    auto extraObjectModel{TrackGeometry(extraObjectVerts, normals, uvs, textureIndices, vertexIndices,
                                                        extraObjectShadingData, extraObjectCenter)};
                    DecodeTextureAnimations(extraObjectModel, extraObjectData.polyData, frdFile, track.trackTextureAssets, true);
                    if (extraObjectData.crosstype == 3) {
                        auto extraObjectEntity{TrackEntity(l, EntityType::XOBJ, extraObjectModel, extraObjectData.animKeyframes,
                                                           extraObjectData.AnimDelay, accumulatedObjectFlags)};
                        for (auto const &frame : extraObjectData.animKeyframes) {
                            auto const &q = frame.od;
                            glm::quat rotation(float(q.w), float(q.x), -float(q.y), -float(q.z));
                            if (glm::dot(rotation, rotation) > 0)
                                rotation = glm::normalize(rotation);
                            else
                                rotation = glm::quat(1, 0, 0, 0);
                            extraObjectEntity.animation.push_back({Utils::FixedToFloat(frame.pt) * TRACK_SCALE_FACTOR, rotation});
                        }
                        constexpr float AnimationTicksPerSecond = 64.f;
                        extraObjectEntity.animationFrameSeconds =
                            std::max(1u, unsigned(extraObjectData.AnimDelay)) / AnimationTicksPerSecond;
                        trackBlock.objects.emplace_back(extraObjectEntity);
                    } else {
                        auto extraObjectEntity{TrackEntity(l, EntityType::XOBJ, extraObjectModel, accumulatedObjectFlags)};
                        trackBlock.objects.emplace_back(extraObjectEntity);
                    }
                }
            }

            for (auto &object : trackBlock.objects) {
                unsigned const objectKind = (object.flags >> 4) & 7;
                constexpr unsigned KnockableObject = 5;
                if (objectKind == KnockableObject && object.animation.empty()) {
                    object.collidable = true;
                    object.dynamic = true;
                    Shared::CentreProp(object);
                }
            }

            Shared::SplitTrackMaterials(trackBlock.objects, track.trackTextureAssets);

            // Road Mesh data
            std::vector<glm::vec3> roadVertices;
            std::vector<glm::vec4> roadShadingData;
            std::vector<uint32_t> vertexIndices;
            std::vector<uint32_t> textureIndices;
            std::vector<glm::vec2> uvs;
            std::vector<glm::vec3> normals;
            uint32_t accumulatedObjectFlags{0u};

            for (uint32_t vertIdx = 0; vertIdx < rawTrackBlock.nVertices; ++vertIdx) {
                roadVertices.emplace_back((rawTrackBlock.vert[vertIdx] * TRACK_SCALE_FACTOR) - rawTrackBlockCenter);
                roadShadingData.emplace_back(TextureUtils::ShadingDataToVec4(Shared::ApplyNFS3Ambient(rawTrackBlock.vertShading[vertIdx], track.sky->lighting)));
            }
            // Get indices from Chunk 4 and 5 for High Res polys, Chunk 6 for Road Lanes
            for (uint32_t lodChunkIdx = 4; lodChunkIdx <= 6; lodChunkIdx++) {
                vertexIndices.clear(); textureIndices.clear(); uvs.clear(); normals.clear();
                accumulatedObjectFlags = 0;
                // If there are no lane markers in the lane chunk, skip
                if ((lodChunkIdx == 6) && (rawTrackBlock.nVertices <= rawTrackBlock.nHiResVert)) {
                    continue;
                }

                // Get the polygon data for this road section
                std::vector<PolygonData> chunkPolygonData{trackPolygonBlock.poly[lodChunkIdx]};
                if (chunkPolygonData.empty()) continue;

                for (uint32_t polyIdx = 0; polyIdx < trackPolygonBlock.sz[lodChunkIdx]; polyIdx++) {
                    TexBlock polygonTexture{frdFile.textureBlocks[chunkPolygonData[polyIdx].textureId]};
                    TrackTextureAsset trackTextureAsset{track.trackTextureAssets.at(polygonTexture.qfsIndex)};
                    std::vector<glm::vec2> transformedUVs{trackTextureAsset.ScaleUVs(polygonTexture.GetUVs(), false, false)};
                    uvs.insert(uvs.end(), transformedUVs.begin(), transformedUVs.end());

                    glm::vec3 normal = Utils::CalculateQuadNormal(
                        rawTrackBlock.vert[chunkPolygonData[polyIdx].vertex[0]], rawTrackBlock.vert[chunkPolygonData[polyIdx].vertex[1]],
                        rawTrackBlock.vert[chunkPolygonData[polyIdx].vertex[2]], rawTrackBlock.vert[chunkPolygonData[polyIdx].vertex[3]]);

                    // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required per-vertex.
                    for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                        normals.emplace_back(normal);
                        vertexIndices.emplace_back(chunkPolygonData[polyIdx].vertex[quadToTriVertNumber]);
                        textureIndices.emplace_back(polygonTexture.qfsIndex);
                    }

                    accumulatedObjectFlags |= chunkPolygonData[polyIdx].flags;
                }
                auto roadModel{
                    TrackGeometry(roadVertices, normals, uvs, textureIndices, vertexIndices, roadShadingData, rawTrackBlockCenter)};
                DecodeTextureAnimations(roadModel, chunkPolygonData, frdFile, track.trackTextureAssets);
                if (lodChunkIdx == 6) {
                    trackBlock.lanes.emplace_back(-1, EntityType::LANE, roadModel, accumulatedObjectFlags);
                } else {
                    trackBlock.track.emplace_back(-1, EntityType::ROAD, roadModel, accumulatedObjectFlags);
                }
            }
            trackBlocks.emplace_back(trackBlock);
        }
        return trackBlocks;
    }

    std::vector<TrackVRoad> Loader::_ParseVirtualRoad(ColFile const &colFile) {
        std::vector<TrackVRoad> virtualRoad;

        for (uint32_t vroadIdx = 0; vroadIdx < colFile.vroadHead.nrec; ++vroadIdx) {
            ColVRoad const &vroad{colFile.vroad[vroadIdx]};

            // Transform NFS3/4 coords into ONFS 3d space
            glm::vec3 position{Utils::FixedToFloat(vroad.refPt) * TRACK_SCALE_FACTOR};
            position.y += 0.2f;

            // Get VROAD right vector
            auto right{(glm::vec3(vroad.right) / 128.f) * TRACK_SCALE_FACTOR};
            auto forward{(glm::vec3(vroad.forward) / 128.f) * TRACK_SCALE_FACTOR};
            auto normal{(glm::vec3(vroad.normal) / 128.f) * TRACK_SCALE_FACTOR};

            glm::vec3 leftWall{(vroad.leftWall / 65536.0f) * right};
            glm::vec3 rightWall{(vroad.rightWall / 65536.0f) * right};

            virtualRoad.emplace_back(position, glm::vec3(0, 0, 0), normal, forward, right, leftWall, rightWall, vroad.unknown);
        }

        return virtualRoad;
    }

    std::vector<TrackEntity> Loader::_ParseCOLModels(ColFile const &colFile, Track const &track, std::vector<TexBlock> &texBlocks) {
        LogInfo("Parsing COL file into ONFS GL structures");
        std::vector<TrackEntity> colEntities;

        for (uint32_t i = 0; i < colFile.objectHead.nrec; ++i) {
            std::vector<uint32_t> indices;
            std::vector<glm::vec2> uvs;
            std::vector<uint32_t> texture_indices;
            std::vector<glm::vec3> verts;
            std::vector<glm::vec4> shading_data;
            std::vector<glm::vec3> norms;

            ColStruct3D s{colFile.struct3D[colFile.object[i].struct3D]};

            for (uint32_t vertIdx = 0; vertIdx < s.nVert; ++vertIdx) {
                verts.emplace_back(s.vertex[vertIdx].pt * TRACK_SCALE_FACTOR);
                shading_data.emplace_back(TextureUtils::ShadingDataToVec4(Shared::ApplyNFS3Ambient(s.vertex[vertIdx].unknown, track.sky->lighting)));
            }
            for (uint32_t polyIdx = 0; polyIdx < s.nPoly; ++polyIdx) {
                // Remap the COL TextureID's using the COL texture block (XBID2)
                ColTextureInfo colTexture{colFile.texture[s.polygon[polyIdx].texture]};
                TexBlock frdTexture{texBlocks.at(colTexture.id)};
                // Retrieve the GL texture for it so can scale UVs into texture array
                TrackTextureAsset trackTextureAsset{track.trackTextureAssets.at(colTexture.id)};
                std::vector<glm::vec2> transformedUVs{trackTextureAsset.ScaleUVs(frdTexture.GetUVs(), false, true)};
                uvs.insert(uvs.end(), transformedUVs.begin(), transformedUVs.end());

                glm::vec3 normal{Utils::CalculateQuadNormal(verts[s.polygon[polyIdx].v[0]], verts[s.polygon[polyIdx].v[1]],
                                                            verts[s.polygon[polyIdx].v[2]], verts[s.polygon[polyIdx].v[3]])};

                // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required per-vertex.
                for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                    indices.emplace_back(s.polygon[polyIdx].v[quadToTriVertNumber]);
                    norms.emplace_back(normal);
                    texture_indices.emplace_back(trackTextureAsset.id);
                }
            }
            glm::vec3 position{glm::vec3(colFile.object[i].ptRef) * TRACK_SCALE_FACTOR};
            colEntities.emplace_back(i, EntityType::GLOBAL,
                                     TrackGeometry(verts, norms, uvs, texture_indices, indices, shading_data, position), 0);
        }

        return colEntities;
    }
} // namespace LibOpenNFS::NFS3
