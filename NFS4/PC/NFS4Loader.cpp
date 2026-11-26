#include "TextureAnimation.h"
#include "TextureMapping.h"
#include "NFS4Loader.h"
#include <Shared/CarLights.h>
#include <Shared/TrackMaterials.h>

#include "FCE/FceFile.h"
#include "FRD/AnimBlock.h"
#include "CollisionData.h"
#include "HeightsFile.h"

#include <../../Shared/VIV/VivArchive.h>
#include <Common/Logging.h>
#include <Common/Utils.h>
#include <Shared/FSH/FshArchive.h>
#include <Shared/CARP/PhysicsData.h>
#include <Shared/HRZ/TrackSky.h>

#include <sstream>
#include <cmath>

namespace LibOpenNFS::NFS4 {
    Car Loader::LoadCar(std::string const &carBasePath, std::string const &carOutPath, NFSVersion version) {
        LogInfo("Loading NFS4 car from %s into %s", carBasePath.c_str(), carOutPath.c_str());

        std::filesystem::path p(carBasePath);
        std::string carName = p.filename().replace_extension("").string();

        std::stringstream vivPath, fcePath, fshPath, fedataPath, carpPath;
        vivPath << carBasePath;
        fcePath << carOutPath;
        fedataPath << carOutPath << "/fedata.eng";
        carpPath << carOutPath << "/carp.txt";

        if (version == NFSVersion::NFS_4) {
            vivPath << "/car.viv";
            fcePath << "/car.fce";
        } else {
            // MCO
            vivPath << ".viv";
            fcePath << "/part.fce";
            fshPath << "../resources/MCO/Data/skins/" << carName.substr(0, carName.size() - 2) << "dec.fsh";
        }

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
        ASSERT(NFS4::FceFile::Load(fcePath.str(), fceFile), "Could not load FCE file: " << fcePath.str());
        if (!FedataFile::Load(fedataPath.str(), fedataFile)) {
            LogWarning("Could not load FeData file: %s", fedataPath.str().c_str());
        }
        if (Shared::CarpFile::Load(carpPath.str(), carpFile)) {
            carPhysicsData = _ParsePhysicsData(carpFile);
        } else {
            LogWarning("Could not load carp.txt file: %s", carpPath.str().c_str());
        }

        if (version == NFSVersion::MCO) {
            if (std::filesystem::exists(fshPath.str())) {
                TextureUtils::ExtractQFS(fshPath.str(), carOutPath + "/Textures/");
            } else {
                LogInfo("Can't find MCO car texture at %s (More work needed to identify when certain fsh's are used)",
                        fshPath.str().c_str());
            }
        }

        Car::MetaData carData{_ParseAssetData(fceFile, fedataFile, version)};
        Shared::FshArchive dashboard;
        FceFile dashboardModel;
        if (version == NFSVersion::NFS_4 && std::filesystem::exists(carOutPath + "/dash.fce") &&
            std::filesystem::exists(carOutPath + "/dash.fsh") && dashboard.Load(carOutPath + "/dash.fsh") &&
            FceFile::Load(carOutPath + "/dash.fce", dashboardModel)) {
            if (auto const *image = dashboard.GetTexture("ds00")) {
                auto cockpit = std::make_shared<Car::MetaData::Cockpit>();
                cockpit->width = image->Width();
                cockpit->height = image->Height();
                cockpit->rgba = image->ToRGBA();
                cockpit->meshes = _ParseAssetData(dashboardModel, fedataFile, version).meshes;
                for (auto const &mesh : cockpit->meshes) {
                    using Lighting = Car::MetaData::Cockpit::Lighting;
                    cockpit->meshLighting.push_back(mesh.name.find("_LDASH") != std::string::npos ? Lighting::LightsOn :
                        mesh.name.find("_DASH") != std::string::npos ? Lighting::LightsOff : Lighting::Always);
                }
                if (dashboardModel.nDummies)
                    cockpit->eyePosition = dashboardModel.dummyCoords[0] * CAR_SCALE_FACTOR;
                carData.cockpit = std::move(cockpit);
            }
        }

        return Car(carData, version, carName, carPhysicsData);
    }

    Track Loader::LoadTrack(std::string const &trackBasePath, Shared::TrackConditions conditions) {
        LogInfo("Loading Track located at %s", trackBasePath.c_str());
        std::filesystem::path p(trackBasePath);
        std::string trackName = p.filename().string();
        std::string frdPath, canPath;
        std::string strip = "k0", trackNameStripped = trackName;
        size_t pos = trackName.find(strip);
        if (pos != std::string::npos) {
            trackNameStripped.replace(pos, strip.size(), "");
        }
        Track track(NFSVersion::NFS_4, trackNameStripped, trackBasePath, trackName);
        track.conditions = conditions;
        auto const conditionSuffix = Shared::TrackConditionSuffix(conditions.night, conditions.weather);

        frdPath = trackBasePath + "/" + "tr.frd";
        // 0041e760 loads slot zero from 00a; 00 is not a race-intro slot.
        canPath = trackBasePath + "/tr00a.can";

        FrdFile frdFile;
        Shared::CanFile canFile;

        // Load FRD file to get track block specific data
        ASSERT(FrdFile::Load(frdPath, frdFile), "Could not load FRD file: " << frdPath);
        // Load camera intro/outro animation data
        if (!Shared::CanFile::Load(canPath, canFile)) {
            LogWarning("Race intro camera unavailable: %s", canPath.c_str());
            canFile = {};
        }
        // High Stakes converts the authored NFS3-scale offsets to world units
        // on load (0041e760). Keep this correction at the asset boundary.
        constexpr float CameraPositionScale = static_cast<float>(1.0 / 1.3);
        for (auto &point : canFile.animPoints)
            for (unsigned axis = 0; axis < 3; ++axis)
                point.pt[axis] = static_cast<int>(std::nearbyint(static_cast<float>(point.pt[axis]) * CameraPositionScale));

        track.nBlocks = frdFile.nBlocks;
        track.sky = std::make_shared<Shared::TrackSky>(Shared::LoadNFS4Sky(p/"sky.qfs",p/("tr"+conditionSuffix+".ini"),conditions,
            static_cast<int>(frdFile.vroadBlocks.size())));
        track.cameraAnimation = canFile.animPoints;
        track.cameraAnimationTicksPerFrame = canFile.ticksPerFrame;
        // 00441af5..00441b24 selects slot 1 for forward-race finishes.
        Shared::CanFile finishCamera;
        auto const finishPath = trackBasePath + "/tr01.can";
        if (Shared::CanFile::Load(finishPath, finishCamera)) {
            for (auto &point : finishCamera.animPoints)
                for (unsigned axis = 0; axis < 3; ++axis)
                    point.pt[axis] = static_cast<int>(std::nearbyint(static_cast<float>(point.pt[axis]) * CameraPositionScale));
            track.finishCameraAnimation = std::move(finishCamera.animPoints);
            track.finishCameraAnimationTicksPerFrame = finishCamera.ticksPerFrame;
        } else LogWarning("Race finish camera unavailable: %s", finishPath.c_str());
        track.trackTextureAssets = _ParseTextures(track);
        std::tie(track.trackBlocks, track.globalObjects) = _ParseFRDModels(frdFile, track);
        track.virtualRoad = _ParseVirtualRoad(frdFile);
        auto collision = std::make_shared<CollisionData>();
        collision->virtualRoad = frdFile.vroadBlocks;
        collision->animatedObjects = CollectAnimatedObjects(frdFile);
        ASSERT(LoadCeilingHeights(p / "heights.sim",collision->virtualRoad.size(),collision->ceilingHeights),
               "Could not load High Stakes ceiling heights: " << p);
        ASSERT(LoadSpeedFile(p / "spdfa.bin",collision->virtualRoad.size(),collision->forwardSpeed),
               "Could not load High Stakes forward speed data: " << p);
        ASSERT(LoadSpeedFile(p / "spdra.bin",collision->virtualRoad.size(),collision->reverseSpeed),
               "Could not load High Stakes reverse speed data: " << p);
        collision->blocks.reserve(frdFile.trackBlocks.size());
        for (auto const &block : frdFile.trackBlocks) {
            auto &neighbours = track.soundNeighbourhoods.emplace_back();
            for (unsigned i = 0; i < neighbours.size(); ++i) neighbours[i] = block.header.nbdData[i].blk;
            collision->blocks.push_back({block.header,block.vertices,block.polyVroadData,
                                        block.polygonData,block.xobj,block.xobj2});
        }
        for (auto const &source : collision->virtualRoad) {
            RoadEnvironment row;
            row.position = source.refPt;
            row.right = source.right;
            row.forward = source.forward;
            auto const flags = source.unknown2[4];
            row.leftCovered = static_cast<std::uint8_t>(flags) == 2;
            row.rightCovered = static_cast<std::uint8_t>(flags >> 8) == 2;
            track.environmentRoad.push_back(row);
        }
        std::string identity = track.name;
        std::transform(identity.begin(), identity.end(), identity.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        for (auto const &source : collision->animatedObjects) {
            CollisionAnimation animation;
            animation.entityID = source.entityIndex;
            animation.delay = source.delay;
            animation.collidable = identity == "park" && source.collisionCandidate;
            auto minimum = source.vertices.at(0), maximum = minimum;
            for (auto const &vertex : source.vertices) {
                minimum = glm::min(minimum, vertex);
                maximum = glm::max(maximum, vertex);
            }
            animation.halfExtent = (maximum - minimum) * .5f;
            for (auto const &frame : source.keyframes)
                animation.frames.push_back({{frame.pt.x, frame.pt.y, frame.pt.z}, {frame.od.x, frame.od.y, frame.od.z, frame.od.w}});
            track.collisionAnimations.push_back(std::move(animation));
        }
        track.nfs4Collision = std::move(collision);

        LogInfo("Track loaded successfully");

        return track;
    }

    FedataFile Loader::LoadCarMenuData(std::string const &carBasePath, std::string const &carOutPath, NFSVersion version) {
         LogInfo("Loading NFS4 car menu data from %s into %s", carBasePath.c_str(), carOutPath.c_str());

        std::filesystem::path p(carBasePath);
        std::string carName = p.filename().replace_extension("").string();
        std::string const fedataFileName = "fedata.eng";

        std::stringstream vivPath, fedataPath;
        vivPath << carBasePath;
        fedataPath << carOutPath << "/" << fedataFileName;

        if (version == NFSVersion::NFS_4) {
            vivPath << "/car.viv";
        } else {
            // MCO
            vivPath << ".viv";
        }

        Shared::VivArchive vivFile;
        FceFile fceFile;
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

    Car::MetaData Loader::_ParseAssetData(FceFile const &fceFile, FedataFile const &fedataFile, NFSVersion version) {
        LogInfo("Parsing FCE File into ONFS Structures");
        Car::MetaData carMetadata;
        // Preserve the existing MCO conversion; its dimensions are a separate format audit.
        auto const modelScale = version == NFSVersion::MCO ? glm::vec3(-1.2f, 1.2f, 1.2f) : CAR_SCALE_FACTOR;
        carMetadata.nfs4ModelHalfSize = fceFile.modelHalfSize;
        carMetadata.nfs4RearEngine = fedataFile.engineLocation != 0;
        if (version == NFSVersion::NFS_4) carMetadata.paintAlphaCodes = {224, 96, 160, 32};

        // Go get car metadata from FEDATA
        carMetadata.name = fedataFile.menuName;

        // Grab colours
        for (uint32_t colourIdx{0}; colourIdx < fceFile.nColours; ++colourIdx) {
            auto [Hp, Sp, Bp, Tp] = fceFile.primaryColours[colourIdx];
            auto [Hs, Ss, Bs, Ts] = fceFile.secondaryColours[colourIdx];
            // Bonus cars such as KNOC have more FCE paint definitions than
            // FEData names. An absent name does not remove the original paint.
            std::string const colourName = colourIdx < fedataFile.primaryColourNames.size() ?
                fedataFile.primaryColourNames[colourIdx] : std::string{};
            Car::Colour originalPrimaryColour(colourName, TextureUtils::HSLToRGB(glm::vec4(Hp, Sp, Bp, Tp)),
                                              TextureUtils::HSLToRGB(glm::vec4(Hs, Ss, Bs, Ts)));
            auto const interior = fceFile.interiorColours[colourIdx];
            auto const driver = fceFile.driverHairColours[colourIdx];
            originalPrimaryColour.colourInterior = TextureUtils::HSLToRGB({interior.H, interior.S, interior.B, interior.T});
            originalPrimaryColour.colourDriver = TextureUtils::HSLToRGB({driver.H, driver.S, driver.B, driver.T});
            carMetadata.colours.emplace_back(originalPrimaryColour);
        }

        for (uint32_t dummyIdx{0}; dummyIdx < fceFile.nDummies; ++dummyIdx) {
            Car::Dummy dummy(fceFile.dummyObjectInfo[dummyIdx].data, fceFile.dummyCoords[dummyIdx] * modelScale);
            Shared::ReadHighStakesLamp(carMetadata.lamps, dummy.name, dummy.position);
            carMetadata.dummies.emplace_back(dummy);
        }

        for (uint32_t partIdx{0}; partIdx < fceFile.nParts; ++partIdx) {
            std::vector<uint32_t> indices;
            std::vector<uint32_t> polygonFlags;
            std::vector<glm::vec3> vertices;
            std::vector<glm::vec3> normals;
            std::vector<glm::vec2> uvs;

            std::string part_name(fceFile.partNames[partIdx]);
            glm::vec3 center{fceFile.partCoords[partIdx] * modelScale};
            FceFile::CarPart const &part{fceFile.carParts[partIdx]};

            vertices.reserve(fceFile.partNumVertices[partIdx]);
            normals.reserve(fceFile.partNumVertices[partIdx]);
            polygonFlags.reserve(fceFile.partNumTriangles[partIdx] * 3);
            indices.reserve(fceFile.partNumTriangles[partIdx] * 3);
            uvs.reserve(fceFile.partNumTriangles[partIdx] * 3);

            for (uint32_t vert_Idx{0}; vert_Idx < fceFile.partNumVertices[partIdx]; ++vert_Idx) {
                vertices.emplace_back(part.vertices[vert_Idx] * modelScale);
            }
            for (uint32_t normal_Idx{0}; normal_Idx < fceFile.partNumVertices[partIdx]; ++normal_Idx) {
                normals.emplace_back(part.normals[normal_Idx] * modelScale);
            }
            for (uint32_t tri_Idx = {0}; tri_Idx < fceFile.partNumTriangles[partIdx]; ++tri_Idx) {
                polygonFlags.emplace_back(part.triangles[tri_Idx].polygonFlags);
                polygonFlags.emplace_back(part.triangles[tri_Idx].polygonFlags);
                polygonFlags.emplace_back(part.triangles[tri_Idx].polygonFlags);
                indices.emplace_back(part.triangles[tri_Idx].vertex[0]);
                indices.emplace_back(part.triangles[tri_Idx].vertex[1]);
                indices.emplace_back(part.triangles[tri_Idx].vertex[2]);
                if (fceFile.isTraffic) {
                    uvs.emplace_back(part.triangles[tri_Idx].uvTable[0], part.triangles[tri_Idx].uvTable[3]);
                    uvs.emplace_back(part.triangles[tri_Idx].uvTable[1], part.triangles[tri_Idx].uvTable[4]);
                    uvs.emplace_back(part.triangles[tri_Idx].uvTable[2], part.triangles[tri_Idx].uvTable[5]);
                } else {
                    uvs.emplace_back(part.triangles[tri_Idx].uvTable[0], version == NFSVersion::MCO
                                                                             ? 1.0f - part.triangles[tri_Idx].uvTable[3]
                                                                             : part.triangles[tri_Idx].uvTable[3]);
                    uvs.emplace_back(part.triangles[tri_Idx].uvTable[1], version == NFSVersion::MCO
                                                                             ? 1.0f - part.triangles[tri_Idx].uvTable[4]
                                                                             : part.triangles[tri_Idx].uvTable[4]);
                    uvs.emplace_back(part.triangles[tri_Idx].uvTable[2], version == NFSVersion::MCO
                                                                             ? 1.0f - part.triangles[tri_Idx].uvTable[5]
                                                                             : part.triangles[tri_Idx].uvTable[5]);
                }
            }
            carMetadata.meshes.emplace_back(part_name, vertices, uvs, normals, indices, polygonFlags, center);
        }

        return carMetadata;
    }

    Car::PhysicsData Loader::_ParsePhysicsData(Shared::CarpFile const &carpFile) {
        return Shared::ToPhysicsData(carpFile);
    }

    std::map<uint32_t, TrackTextureAsset> Loader::_ParseTextures(Track const &track) {
        Shared::FshArchive archive;
        ASSERT(archive.Load(track.texturePath, true),
               "Failed to load texture archive: " << track.texturePath << " - " << archive.LastError());

        std::map<uint32_t, TrackTextureAsset> textureAssetMap;
        size_t max_width{0}, max_height{0};

        uint32_t texId{0};
        for (auto const &tex : archive.Textures()) {
            // Find the maximum width and height for UV scaling
            max_width = tex.Width() > max_width ? tex.Width() : max_width;
            max_height = tex.Height() > max_height ? tex.Height() : max_height;

            // Get pixel data directly from FSH as RGBA
            textureAssetMap[texId] = TrackTextureAsset(texId, tex.Width(), tex.Height(), tex.ToRGBA());
            for (auto const &text : tex.TextAttachments())
                if (text.find("<additive>") != std::string::npos)
                    textureAssetMap[texId].blend = TrackBlend::Additive;
            texId++;
        }

        Shared::FshArchive effects;
        auto const effectsPath = std::filesystem::path(track.texturePath).parent_path().parent_path().parent_path() / "gameart/sfx.fsh";
        if (!effects.Load(effectsPath.string()))
            throw std::runtime_error("Could not load High Stakes lane textures: " + effectsPath.string());
        for (uint32_t lane = 0; lane < LANE_TEXTURE_COUNT; ++lane) {
            auto const *texture = effects.GetTexture("lin" + std::to_string(lane));
            if (!texture) throw std::runtime_error("Missing High Stakes lane texture lin" + std::to_string(lane));
            auto const id = texId + lane;
            textureAssetMap[id] = TrackTextureAsset(id, texture->Width(), texture->Height(), texture->ToRGBA());
            max_width = std::max(max_width, size_t(texture->Width()));
            max_height = std::max(max_height, size_t(texture->Height()));
        }

        // Now that maximum width/height is known, set the Max U/V for the texture
        for (auto &[id, textureAsset] : textureAssetMap) {
            // Attempt to remove potential for sampling texture from transparent area
            textureAsset.maxU = (static_cast<float>(textureAsset.width) / static_cast<float>(max_width)) - 0.005f;
            textureAsset.maxV = (static_cast<float>(textureAsset.height) / static_cast<float>(max_height)) - 0.005f;
        }

        return textureAssetMap;
    }

    std::pair<std::vector<TrackBlock>, std::vector<TrackEntity>> Loader::_ParseFRDModels(FrdFile const &frdFile, Track &track) {
        LogInfo("Parsing FRD file into ONFS GL structures");
        std::vector<TrackBlock> trackBlocks;
        auto const laneTextureBase = static_cast<uint32_t>(track.trackTextureAssets.size()) - LANE_TEXTURE_COUNT;
        trackBlocks.reserve(frdFile.nBlocks);
        std::vector<TrackEntity> globalObjects;
        uint32_t vroadCount{0};
        uint32_t roadsideIndex = 0;
        std::map<unsigned, glm::vec3> breakablePositions;
        for (auto const &block : frdFile.trackBlocks)
            for (auto const &reference : block.xobj)
                if ((reference.collision & 3) == 2)
                    breakablePositions[reference.globalno] = Utils::FixedToFloat(reference.pt);

        for (uint32_t trackblockIdx{0}; trackblockIdx < frdFile.nBlocks; ++trackblockIdx) {
            TrkBlock const &rawTrackBlock{frdFile.trackBlocks[trackblockIdx]};

            glm::vec3 rawTrackBlockCenter{rawTrackBlock.header.ptCentre * TRACK_SCALE_FACTOR};
            std::vector<uint32_t> trackBlockNeighbourIds;
            std::vector<glm::vec3> trackBlockVerts;
            std::vector<glm::vec4> trackBlockShadingData;

            // Get neighbouring block IDs
            for (auto &neighbourBlockData : rawTrackBlock.header.nbdData) {
                if (neighbourBlockData.blk == -1) {
                    break;
                }
                trackBlockNeighbourIds.emplace_back(neighbourBlockData.blk);
            }

            // Build the base OpenNFS trackblock, to hold all the geometry and virtual road data, lights, sounds etc.
            // for this portion of track
            TrackBlock trackBlock(trackblockIdx, rawTrackBlockCenter, vroadCount, rawTrackBlock.header.nPositions, trackBlockNeighbourIds);
            vroadCount += rawTrackBlock.header.nPositions;

            // Light and sound sources
            for (uint32_t lightNum{0}; lightNum < rawTrackBlock.header.nLightsrc.num; ++lightNum) {
                glm::vec3 lightCenter{Utils::FixedToFloat(rawTrackBlock.lightsrc[lightNum].refpoint) * TRACK_SCALE_FACTOR};
                trackBlock.lights.emplace_back(lightNum, lightCenter, rawTrackBlock.lightsrc[lightNum].type);
            }
            for (uint32_t soundNum{0}; soundNum < rawTrackBlock.header.nSoundsrc.num; ++soundNum) {
                glm::vec3 soundCenter{Utils::FixedToFloat(rawTrackBlock.soundsrc[soundNum].refpoint) * TRACK_SCALE_FACTOR};
                trackBlock.sounds.emplace_back(soundNum, soundCenter, rawTrackBlock.soundsrc[soundNum].type,
                                               rawTrackBlock.soundsrc[soundNum].refpoint);
            }

            // Get Trackblock roadVertices and per-vertex shading data
            for (uint32_t vertIdx{0}; vertIdx < rawTrackBlock.header.nObjectVert; ++vertIdx) {
                trackBlockVerts.emplace_back((rawTrackBlock.vertices[vertIdx] * TRACK_SCALE_FACTOR) - rawTrackBlockCenter);
                trackBlockShadingData.emplace_back(TextureUtils::ShadingDataToVec4(Shared::ApplyNFS4Ambient(rawTrackBlock.shadingVertices[vertIdx], track.sky->lighting)));
            }

            // ExtraObjects
            for (auto &extraObject : rawTrackBlock.extraObjects) {
                // Iterate through objects in objpoly block up to num objects
                for (uint32_t objectIdx{0}; objectIdx < extraObject.nObjects; ++objectIdx) {
                    // Mesh Data
                    std::vector<glm::vec3> extraObjectVerts;
                    std::vector<glm::vec4> extraObjectShadingData;
                    std::vector<uint32_t> vertexIndices;
                    std::vector<uint32_t> textureIndices;
                    std::vector<glm::vec2> xobj_uvs;
                    std::vector<glm::vec3> normals;
                    uint32_t accumulatedObjectFlags{0u};

                    // Get the Extra object data for this trackblock object from the global xobj table
                    auto const &object{extraObject.objectBlocks.at(objectIdx)};
                    auto const &objectHeader{extraObject.objectHeaders.at(objectIdx)};

                    for (uint32_t vertIdx{0}; vertIdx < objectHeader.nVertices; ++vertIdx) {
                        extraObjectVerts.emplace_back(object->vertices[vertIdx] * TRACK_SCALE_FACTOR);
                        extraObjectShadingData.emplace_back(TextureUtils::ShadingDataToVec4(Shared::ApplyNFS4Ambient(object->shadingVertices[vertIdx], track.sky->lighting)));
                    }

                    for (uint32_t polyIdx{0}; polyIdx < objectHeader.nPolygons; ++polyIdx) {
                        auto const &polygon{object->polygons.at(polyIdx)};

                        // Store into the track texture map if referenced by a polygon
                        if (!track.trackTextureAssets.contains(polygon.texture_id())) {
                            LogWarning("Texture: %d doesn't exist in loaded texture map, dummying", polygon.texture_id());
                            track.trackTextureAssets[polygon.texture_id()] =
                                TrackTextureAsset(polygon.texture_id(), UINT32_MAX, UINT32_MAX, "", "");
                        }

                        /// Convert the UV's into ONFS space, to enable tiling/mirroring etc based on NFS texture
                        // flags
                        TrackTextureAsset trackTextureAsset{track.trackTextureAssets.at(polygon.texture_id())};
                        auto const transformedUVs = TextureCoordinates(polygon, trackTextureAsset);
                        xobj_uvs.insert(xobj_uvs.end(), transformedUVs.begin(), transformedUVs.end());

                        glm::vec3 const normal{
                            Utils::CalculateQuadNormal(extraObjectVerts[polygon.vertex[0]], extraObjectVerts[polygon.vertex[1]],
                                                       extraObjectVerts[polygon.vertex[2]], extraObjectVerts[polygon.vertex[3]])};

                        // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required
                        // per-vertex.
                        for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                            normals.emplace_back(normal);
                            vertexIndices.emplace_back(polygon.vertex[quadToTriVertNumber]);
                            textureIndices.emplace_back(polygon.texture_id());
                        }

                        accumulatedObjectFlags |= polygon.texflags;
                    }
                    glm::vec3 extraObjectCenter{objectHeader.pt * TRACK_SCALE_FACTOR};
                    auto extraObjectModel{TrackGeometry(extraObjectVerts, normals, xobj_uvs, textureIndices, vertexIndices,
                                                        extraObjectShadingData, extraObjectCenter)};
                    DecodeTextureAnimations(extraObjectModel, object->polygons, track.trackTextureAssets);
                    auto &entity =
                        trackBlock.objects.emplace_back(roadsideIndex, EntityType::XOBJ, extraObjectModel, accumulatedObjectFlags);
                    // Reference IDs omit some non-interactive meshes. Associate
                    // using the authored origin, before recentering the body.
                    constexpr float ReferenceToleranceSquared = .0001f;
                    for (auto const &[id, position] : breakablePositions) {
                        auto const offset = position - objectHeader.pt;
                        if (glm::dot(offset, offset) > ReferenceToleranceSquared)
                            continue;
                        entity.entityID = id;
                        entity.collidable = entity.dynamic = true;
                        Shared::CentreProp(entity);
                        breakablePositions.erase(id); // Coincident props still consume distinct state IDs.
                        break;
                    }
                    ++roadsideIndex;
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

            for (uint32_t vertIdx{0}; vertIdx < rawTrackBlock.header.nVertices; ++vertIdx) {
                roadVertices.emplace_back((rawTrackBlock.vertices[vertIdx] * TRACK_SCALE_FACTOR) - rawTrackBlockCenter);
                roadShadingData.emplace_back(TextureUtils::ShadingDataToVec4(Shared::ApplyNFS4Ambient(rawTrackBlock.shadingVertices[vertIdx], track.sky->lighting)));
            }

            // Get indices from Chunks 4+ for High Res polys, Chunk 6 for Road Lanes
            for (uint32_t lodChunkIdx = PolygonChunkType::HIGH_RES_TRACK; lodChunkIdx <= PolygonChunkType::HIGH_RES_MISC4; ++lodChunkIdx) {
                // Each chunk owns its triangles. Carrying these arrays forward
                // duplicates road geometry and mixes it into the lane overlay.
                vertexIndices.clear();
                textureIndices.clear();
                uvs.clear();
                normals.clear();
                accumulatedObjectFlags = 0;
                // Get the polygon data for this road section
                auto const &chunkPolygonData{rawTrackBlock.polygonData.at(lodChunkIdx)};
                if (chunkPolygonData.empty()) continue;

                for (uint32_t polyIdx{0}; polyIdx < rawTrackBlock.header.sz[lodChunkIdx]; ++polyIdx) {
                    auto const &polygon{chunkPolygonData[polyIdx]};
                    auto const textureId = polygon.texture_id() + (lodChunkIdx == PolygonChunkType::LANES ? laneTextureBase : 0);
                    // Convert the UV's into ONFS space, to enable tiling/mirroring etc based on NFS texture flags
                    if (!track.trackTextureAssets.contains(textureId)) {
                        track.trackTextureAssets[textureId] = TrackTextureAsset(textureId, 64, 64, "", "");
                    }
                    TrackTextureAsset trackTextureAsset{track.trackTextureAssets.at(textureId)};
                    auto const transformedUVs = TextureCoordinates(polygon, trackTextureAsset);
                    uvs.insert(uvs.end(), transformedUVs.begin(), transformedUVs.end());

                    glm::vec3 const normal{
                        Utils::CalculateQuadNormal(rawTrackBlock.vertices[polygon.vertex[0]], rawTrackBlock.vertices[polygon.vertex[1]],
                                                   rawTrackBlock.vertices[polygon.vertex[2]], rawTrackBlock.vertices[polygon.vertex[3]])};

                    // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required per-vertex.
                    for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                        normals.emplace_back(normal);
                        vertexIndices.emplace_back(polygon.vertex[quadToTriVertNumber]);
                        textureIndices.emplace_back(textureId);
                    }

                    accumulatedObjectFlags |= polygon.texflags;
                }
                auto roadModel{
                    TrackGeometry(roadVertices, normals, uvs, textureIndices, vertexIndices, roadShadingData, rawTrackBlockCenter)};
                DecodeTextureAnimations(roadModel, chunkPolygonData, track.trackTextureAssets, lodChunkIdx == PolygonChunkType::LANES ? laneTextureBase : 0);
                if (lodChunkIdx == PolygonChunkType::LANES) {
                    trackBlock.lanes.emplace_back(-1, EntityType::LANE, roadModel, accumulatedObjectFlags);
                } else {
                    trackBlock.track.emplace_back(-1, EntityType::ROAD, roadModel, accumulatedObjectFlags);
                }
            }

            Shared::SplitTrackMaterials(trackBlock.track, track.trackTextureAssets);
            Shared::SplitTrackMaterials(trackBlock.lanes, track.trackTextureAssets);
            trackBlocks.push_back(trackBlock);
        }

        // Global Objects
        uint32_t globalEntityIndex = 0;
        for (auto &globalObject : frdFile.globalObjects) {
            // Iterate through objects in objpoly block up to num objects
            for (uint32_t objectIdx{0}; objectIdx < globalObject.nObjects; ++objectIdx) {
                auto const entityIndex = globalEntityIndex++;
                // Mesh Data
                std::vector<glm::vec3> extraObjectVerts;
                std::vector<glm::vec4> extraObjectShadingData;
                std::vector<uint32_t> vertexIndices;
                std::vector<uint32_t> textureIndices;
                std::vector<glm::vec2> xobj_uvs;
                std::vector<glm::vec3> normals;
                uint32_t accumulatedObjectFlags{0u};

                // Get the Extra object data for this trackblock object from the global xobj table
                auto const &object{globalObject.objectBlocks.at(objectIdx)};
                auto const &objectHeader{globalObject.objectHeaders.at(objectIdx)};

                std::vector<AnimKeyframe> AnimKeyframes;
                uint16_t animDelay{};
                if (objectHeader.type == XObjHeader::Type::ANIMATED) {
                    auto animBlock = static_cast<AnimBlock const *>(object.get());
                    AnimKeyframes = animBlock->keyframes;
                    animDelay = animBlock->delay;
                }

                for (uint32_t vertIdx{0}; vertIdx < objectHeader.nVertices; ++vertIdx) {
                    extraObjectVerts.emplace_back(object->vertices[vertIdx] * TRACK_SCALE_FACTOR);
                    extraObjectShadingData.emplace_back(TextureUtils::ShadingDataToVec4(Shared::ApplyNFS4Ambient(object->shadingVertices[vertIdx], track.sky->lighting)));
                }

                for (uint32_t polyIdx{0}; polyIdx < objectHeader.nPolygons; ++polyIdx) {
                    auto const &polygon{object->polygons.at(polyIdx)};

                    // Store into the track texture map if referenced by a polygon
                    if (!track.trackTextureAssets.contains(polygon.texture_id())) {
                        LogWarning("Texture: %d doesn't exist in loaded texture map, dummying", polygon.texture_id());
                        track.trackTextureAssets[polygon.texture_id()] =
                            TrackTextureAsset(polygon.texture_id(), UINT32_MAX, UINT32_MAX, "", "");
                    }

                    /// Convert the UV's into ONFS space, to enable tiling/mirroring etc based on NFS texture
                    // flags
                    TrackTextureAsset trackTextureAsset{track.trackTextureAssets.at(polygon.texture_id())};
                    auto const transformedUVs = TextureCoordinates(polygon, trackTextureAsset);
                    xobj_uvs.insert(xobj_uvs.end(), transformedUVs.begin(), transformedUVs.end());

                    glm::vec3 const normal{
                        Utils::CalculateQuadNormal(extraObjectVerts[polygon.vertex[0]], extraObjectVerts[polygon.vertex[1]],
                                                   extraObjectVerts[polygon.vertex[2]], extraObjectVerts[polygon.vertex[3]])};

                    // Two triangles per raw quad, hence 6 vertices. Normal data and texture index required
                    // per-vertex.
                    for (auto &quadToTriVertNumber : quadToTriVertNumbers) {
                        normals.emplace_back(normal);
                        vertexIndices.emplace_back(polygon.vertex[quadToTriVertNumber]);
                        textureIndices.emplace_back(polygon.texture_id());
                    }

                    accumulatedObjectFlags |= polygon.texflags;
                }
                glm::vec3 extraObjectCenter{objectHeader.pt * TRACK_SCALE_FACTOR};
                if (!AnimKeyframes.empty())
                    extraObjectCenter = Utils::FixedToFloat(AnimKeyframes.front().pt) * TRACK_SCALE_FACTOR;
                auto extraObjectModel{TrackGeometry(extraObjectVerts, normals, xobj_uvs, textureIndices, vertexIndices,
                                                    extraObjectShadingData, extraObjectCenter)};
                DecodeTextureAnimations(extraObjectModel, object->polygons, track.trackTextureAssets);
                if (AnimKeyframes.empty()) {
                    globalObjects.emplace_back(static_cast<uint32_t>(globalObjects.size()), EntityType::GLOBAL, extraObjectModel, accumulatedObjectFlags);
                } else {
                    globalObjects.emplace_back(entityIndex, EntityType::GLOBAL, extraObjectModel, AnimKeyframes, animDelay,
                                               accumulatedObjectFlags);
                }
            }
        }

        Shared::SplitTrackMaterials(globalObjects, track.trackTextureAssets);
        return {trackBlocks, globalObjects};
    }

    std::vector<TrackVRoad> Loader::_ParseVirtualRoad(FrdFile const &frdFile) {
        std::vector<TrackVRoad> virtualRoad;

        for (uint32_t vroadIdx{0}; vroadIdx < frdFile.numVRoad; ++vroadIdx) {
            VRoadBlock vroad{frdFile.vroadBlocks.at(vroadIdx)};

            // Transform NFS3/4 coords into ONFS 3d space
            glm::vec3 position{vroad.refPt * TRACK_SCALE_FACTOR};
            position.y += 0.2f;
            // HS stores floating-point directions, unlike NFS3's signed bytes.
            auto right{vroad.right * TRACK_SCALE_FACTOR};
            auto forward{vroad.forward * TRACK_SCALE_FACTOR};
            auto normal{vroad.normal * TRACK_SCALE_FACTOR};

            glm::vec3 leftWall{vroad.leftWall * right};
            glm::vec3 rightWall{vroad.rightWall * right};

            virtualRoad.emplace_back(position, glm::vec3(0, 0, 0), normal, forward, right, leftWall, rightWall, vroad.unknown2[0]);
        }

        return virtualRoad;
    }
} // namespace LibOpenNFS::NFS4
