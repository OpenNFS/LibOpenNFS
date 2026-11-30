#include "NFS2Loader.h"

#include "Common/Logging.h"
#include "Common/TextureUtils.h"
#include "Shared/VIV/VivArchive.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <set>

namespace LibOpenNFS::NFS2 {
    namespace {
        // A car's QFS textures with pixel data, keyed by the texture IDs the GEO polygons are remapped to (their 4 character names)
        std::map<uint32_t, TrackTextureAsset> ParseCarTextures(std::string const &qfsPath, std::map<std::string, uint32_t> &textureIds) {
            Shared::FshArchive archive;
            if (!archive.Load(qfsPath)) {
                LogWarning("Failed to load car texture archive: %s - %s", qfsPath.c_str(), archive.LastError().c_str());
                return {};
            }

            std::map<uint32_t, TrackTextureAsset> textures;
            size_t max_width{0}, max_height{0};
            uint32_t texId{0};
            for (auto const &tex : archive.Textures()) {
                max_width = tex.Width() > max_width ? tex.Width() : max_width;
                max_height = tex.Height() > max_height ? tex.Height() : max_height;

                std::vector<uint8_t> pixels = tex.ToRGBA();
                // Palette index 255 is the colour key of 8-bit car textures (TailsLab EacPalette "last_color_transparent")
                if (tex.Format() == Shared::PixelFormat::Indexed8Bit) {
                    auto const &indices = tex.RawData();
                    for (size_t i = 0; i < indices.size() && i * 4 + 3 < pixels.size(); ++i) {
                        if (indices[i] == 0xFF) {
                            pixels[i * 4 + 3] = 0;
                        }
                    }
                }
                textureIds[tex.Name()] = texId;
                textures[texId] = TrackTextureAsset(texId, tex.Width(), tex.Height(), std::move(pixels));
                texId++;
            }

            // Textures are packed into an array of the largest texture's size, scale UVs down to each one's area
            for (auto &[id, textureAsset] : textures) {
                textureAsset.maxU = (static_cast<float>(textureAsset.width) / static_cast<float>(max_width)) - 0.005f;
                textureAsset.maxV = (static_cast<float>(textureAsset.height) / static_cast<float>(max_height)) - 0.005f;
            }

            return textures;
        }

        // nfs2sen Color_HsvToRgb 0x446608 (nfs-web nfs2HsvToRgb): h 0..255, s and v 0..256 -> r, g, b 0..256, the exe's integer maths
        glm::ivec3 HsvToRgb(int32_t const h, int32_t const s, int32_t const v) {
            if (v < 1) {
                return {0, 0, 0};
            }
            if (s < 1) {
                return glm::clamp(glm::ivec3(v), 0, 0x100);
            }
            // The exe's rounding fixed point multiply, for non-negative operands
            auto const fixmul = [](int64_t const a, int64_t const b) { return static_cast<int32_t>((a * b + 0x8000) >> 16); };
            int32_t const sector = (h * 6) >> 8;
            int32_t const f = (h * 6 - sector * 256) << 8;
            int32_t const p = ((0x100 - s) * v) >> 8;
            int32_t const q = ((0x100 - fixmul(s, f)) * v) >> 8;
            int32_t const t = ((0x100 - fixmul(s, 0x10000 - f)) * v) >> 8;
            std::array<glm::ivec3, 6> const sectors{{{v, t, p}, {q, v, p}, {p, v, t}, {p, q, v}, {t, p, v}, {v, p, q}}};
            return glm::clamp(sectors[sector % 6], 0, 0x100);
        }

        // CARMODEL/PC/CARHSVT.SJH: the race car paints, int32 h, s, v and mid each (nfs2sen g_car_hsvt 0x4c5820 entries 0..23)
        std::vector<Car::Colour> ParseCarPaints(std::filesystem::path const &hsvtPath) {
            std::ifstream hsvt(hsvtPath, std::ios::binary);
            if (!hsvt.is_open()) {
                LogWarning("No car paint table at %s, cars will be painted randomly", hsvtPath.string().c_str());
                return {};
            }

            std::vector<Car::Colour> paints;
            std::array<int32_t, 4> entry{};
            while (hsvt.read(reinterpret_cast<char *>(entry.data()), sizeof(entry))) {
                auto const &[h, s, v, mid] = entry;
                glm::ivec3 const rgb{HsvToRgb(h, s, v)};
                Car::Colour paint("HSVT " + std::to_string(paints.size()), glm::vec4(glm::min(glm::vec3(rgb), 255.f) / 255.f, 1.f));
                paint.paintMid = static_cast<uint8_t>(glm::clamp(mid, 1, 0xFF));
                paints.push_back(paint);
            }
            return paints;
        }

        // nfs2sen g_model_names 0x4c5fe0: index = the game's car type, below kRaceCarModels the race cars (nfs-web NFS2_MODEL_NAMES)
        constexpr std::array<std::string_view, 44> kModelNames{
            "MCF1", "FF50", "F355", "GT90", "IDGO", "MACH", "JAGR", "LGT1", "ESPR", "NAZC", "CALA", "ISDE", "CHEV", "DAYT", "FUTR",
            "CITR", "OPP",  "TRAF", "CITR", "COMC", "SBUS", "SEMI", "VANA", "QUAT", "VOLW", "YJ",   "MERC", "VWFB", "MIAT", "BUG",
            "LAND", "ARMY", "BMW5", "SNOW", "MONO", "LIMO", "MIAT", "SBUS", "SBUS", "SBUS", "CRAT", "CART", "OUTH", "TREX"};
        constexpr int32_t kRaceCarModels{0xF};

        int32_t ModelOfName(std::string name) {
            std::ranges::transform(name, name.begin(), ::toupper);
            auto const it = std::ranges::find(kModelNames, name);
            return it == kModelNames.end() ? -1 : static_cast<int32_t>(std::distance(kModelNames.begin(), it));
        }

        // R3DCar_LayoutOfModel 0x45b7f8: the car type's row of the part layout table
        size_t LayoutOfModel(int32_t const model) {
            switch (model) {
            case 1:
            case 9:
            case 0xD:
                return 4;
            case 4:
                return 1;
            case 5:
                return 2;
            case 0xB:
            case 0xE:
                return 5;
            case 0xC:
                return 3;
            default:
                return 0;
            }
        }

        // nfs2sea g_car_part_layouts 0x4d8650 byte 0 per part: the 3Dfx reflection, 0 none, 1 or 2 (nfs-web NFS2_CAR_PART_LAYOUTS)
        constexpr std::array<std::array<uint8_t, 26>, 6> kPartReflections{{
            {1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0},
            {0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0},
            {0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0},
            {0, 2, 0, 2, 2, 2, 2, 2, 2, 1, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 0, 0, 0},
            {2, 2, 0, 2, 2, 2, 2, 2, 2, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0, 0},
            {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 0, 0, 0},
        }};

        uint8_t PartReflection(int32_t const model, uint32_t const partIdx) {
            if (model < 0 || model >= kRaceCarModels || partIdx >= kPartReflections[0].size()) {
                return 0;
            }
            return kPartReflections[LayoutOfModel(model)][partIdx];
        }

        // The vertices nfs2sea's normals take of a polygon: 4 with flag bit 1 (UV flip), else 3 (TailsLab _geo_normal_corners)
        size_t NormalCorners(uint32_t const texMapType) {
            return (texMapType & 0x2) ? 4 : 3;
        }

        // nfs2sea Math_TriangleNormal 0x46f490 / Math_QuadNormal 0x46f430 on the raw 8.8 vertices, negated with flag bit 2
        // (TailsLab geo_polygon_normal)
        glm::vec3 GeoPolygonNormal(std::vector<glm::i16vec3> const &vertices, PC::POLY_3D const &polygon) {
            size_t const nCorners{NormalCorners(polygon.texMapType)};
            for (size_t i = 0; i < nCorners; ++i) {
                if (polygon.vertex[i] >= vertices.size()) {
                    return glm::vec3(0.f);
                }
            }
            auto const safeNormalize = [](glm::vec3 const v) { return glm::length(v) > 0.f ? glm::normalize(v) : glm::vec3(0.f); };
            glm::vec3 const a{vertices[polygon.vertex[0]]}, b{vertices[polygon.vertex[1]]}, c{vertices[polygon.vertex[2]]};
            glm::vec3 normal{safeNormalize(glm::cross(b - a, c - a))};
            if (nCorners == 4) {
                glm::vec3 const d{vertices[polygon.vertex[3]]};
                normal = safeNormalize(normal + safeNormalize(glm::cross(c - a, d - a)));
            }
            return (polygon.texMapType & 0x4) ? -normal : normal;
        }

        // nfs2sea R3DCar_ComputeVoodooNormals 0x46ed80 (TailsLab geo_vertex_normals): the vertex normals of each part for the 3Dfx
        // reflections, none for parts with 126 or more vertices or 66 or more polygons. A vertex's normal is the sum of the normals
        // of the first 8 polygons of its part using it, plus, for parts 0..19 but 2, 9 and 10, those of the polygons of the other
        // parts 0..19 (but 0, 2, 9, 10, 11) with a corner within 12/256 m of it on every axis, normalized, x zeroed for a vertex at
        // x = 0. (0, 0, 0) for a vertex of no polygon
        std::vector<std::vector<glm::vec3>> GeoVertexNormals(GeoFile<PC> const &geoFile) {
            constexpr size_t kMaxVertices{0x7E}, kMaxPolygons{0x42}, kListedVertices{0x7D}, kMaxVertexPolygons{8};
            constexpr int32_t kTouchDistance{12};
            constexpr size_t kNeighbourParts{20};
            constexpr std::array<size_t, 3> kPartsWithoutNeighbours{2, 9, 10};
            constexpr std::array<size_t, 5> kPartsNotNeighbours{0, 2, 9, 10, 11};

            auto const &parts = geoFile.blocks;
            std::vector<std::vector<glm::vec3>> polygonNormals;
            for (auto const &part : parts) {
                auto &normals = polygonNormals.emplace_back();
                for (auto const &polygon : part.polygons) {
                    normals.push_back(GeoPolygonNormal(part.vertices, polygon));
                }
            }
            std::vector<size_t> candidates;
            for (size_t q = 0; q < std::min(kNeighbourParts, parts.size()); ++q) {
                if (!parts[q].polygons.empty() && std::ranges::find(kPartsNotNeighbours, q) == kPartsNotNeighbours.end()) {
                    candidates.push_back(q);
                }
            }
            auto const touch = [](glm::i16vec3 const a, glm::i16vec3 const b) {
                return glm::all(glm::lessThanEqual(glm::abs(glm::ivec3(a) - glm::ivec3(b)), glm::ivec3(kTouchDistance)));
            };

            std::vector<std::vector<glm::vec3>> result;
            for (size_t p = 0; p < parts.size(); ++p) {
                auto const &part = parts[p];
                auto &normals = result.emplace_back();
                if (part.polygons.empty() || part.vertices.size() >= kMaxVertices || part.polygons.size() >= kMaxPolygons) {
                    continue;
                }
                std::vector<std::vector<size_t>> listed(part.vertices.size());
                for (size_t i = 0; i < part.polygons.size(); ++i) {
                    for (size_t corner = 0; corner < NormalCorners(part.polygons[i].texMapType); ++corner) {
                        size_t const v{part.polygons[i].vertex[corner]};
                        if (v < std::min(kListedVertices, listed.size()) && listed[v].size() < kMaxVertexPolygons) {
                            listed[v].push_back(i);
                        }
                    }
                }
                bool const hasNeighbours{p < kNeighbourParts &&
                                         std::ranges::find(kPartsWithoutNeighbours, p) == kPartsWithoutNeighbours.end()};
                for (size_t v = 0; v < listed.size(); ++v) {
                    if (listed[v].empty()) {
                        normals.emplace_back(0.f);
                        continue;
                    }
                    glm::vec3 total{0.f};
                    for (size_t const i : listed[v]) {
                        total += polygonNormals[p][i];
                    }
                    for (size_t const q : hasNeighbours ? candidates : std::vector<size_t>{}) {
                        if (q == p) {
                            continue;
                        }
                        for (size_t j = 0; j < parts[q].polygons.size(); ++j) {
                            auto const &polygon = parts[q].polygons[j];
                            for (size_t corner = 0; corner < NormalCorners(polygon.texMapType); ++corner) {
                                if (polygon.vertex[corner] < parts[q].vertices.size() &&
                                    touch(part.vertices[v], parts[q].vertices[polygon.vertex[corner]])) {
                                    total += polygonNormals[q][j];
                                    break;
                                }
                            }
                        }
                    }
                    glm::vec3 normal{glm::length(total) > 0.f ? glm::clamp(glm::normalize(total), -1.f, 1.f) : glm::vec3(0.f)};
                    if (part.vertices[v].x == 0) {
                        normal.x = 0.f;
                    }
                    normals.push_back(normal);
                }
            }
            return result;
        }

        // NFS2 SE keeps the car GEOs in SIM/CARDATA/CARDATA.VIV, names in mixed case: extract the car's next to its textures
        std::string ExtractSeCarGeo(std::filesystem::path const &vivPath, std::string const &carName, std::string const &carOutPath) {
            Shared::VivArchive vivFile;
            ASSERT(Shared::VivArchive::Load(vivPath.string(), vivFile), "Could not open VIV file: " << vivPath.string());
            std::string wanted{carName + ".geo"};
            std::ranges::transform(wanted, wanted.begin(), ::tolower);
            for (auto const &file : vivFile.files) {
                std::string name{file.filename};
                std::string lowerName{name};
                std::ranges::transform(lowerName, lowerName.begin(), ::tolower);
                if (lowerName == wanted) {
                    ASSERT(Shared::VivArchive::ExtractFile(carOutPath, vivFile, name), "Could not extract " << name << " from " << vivPath);
                    return carOutPath + "/" + name;
                }
            }
            ASSERT(false, "No " << wanted << " in " << vivPath.string());
            return {};
        }
    } // namespace

    template <typename Platform>
    Car Loader<Platform>::LoadCar(std::string const &carBasePath, std::string const &carOutPath, NFSVersion nfsVersion) {
        std::filesystem::path p(carBasePath);
        std::string carName = p.filename().string();

        std::string geoPath = carBasePath + ".geo";
        std::string pshPath = carBasePath + ".psh";
        std::string qfsPath = carBasePath + ".qfs";

        // Polygons reference textures by name, remap them to IDs of the texture array
        std::map<std::string, uint32_t> remappedTextureIds;
        std::map<uint32_t, TrackTextureAsset> carTextures;

        switch (nfsVersion) {
        case NFSVersion::NFS_3_PS1:
        case NFSVersion::NFS_2_PS1: {
            Shared::FshArchive archive;
            archive.Load(pshPath);
            ASSERT(archive.ExtractAll(carOutPath), "Failed to extract NFS2/3 PSX car texture)");
        } break;
        case NFSVersion::NFS_2:
        case NFSVersion::NFS_2_SE:
            TextureUtils::ExtractQFS(qfsPath, carOutPath);
            carTextures = ParseCarTextures(qfsPath, remappedTextureIds);
            break;
        default:
            ASSERT(false, "Poop");
        }

        if (nfsVersion == NFSVersion::NFS_2_SE) {
            geoPath = ExtractSeCarGeo(p.parent_path().parent_path().parent_path() / "sim/cardata/cardata.viv", carName, carOutPath);
        }

        GeoFile<Platform> geoFile;
        ASSERT(GeoFile<Platform>::Load(geoPath, geoFile), "Could not load GEO file: " << geoPath);

        Car::MetaData carData = _ParseGEOModels(geoFile, remappedTextureIds, carTextures);
        carData.textures = std::move(carTextures);
        carData.nfs2Model = ModelOfName(carName);
        if (nfsVersion == NFSVersion::NFS_2 || nfsVersion == NFSVersion::NFS_2_SE) {
            carData.colours = ParseCarPaints(p.parent_path() / "carhsvt.sjh");
        }
        // The 3Dfx reflections are drawn by the 3Dfx build of NFS2 SE only (nfs2sea.exe), on race cars
        if (nfsVersion == NFSVersion::NFS_2_SE && std::is_same_v<Platform, PC>) {
            for (size_t partIdx = 0; partIdx < carData.meshes.size(); ++partIdx) {
                carData.meshes[partIdx].reflection = PartReflection(carData.nfs2Model, partIdx);
            }
        }
        return Car(carData, nfsVersion, carName, true);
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
        track.trackTextureAssets = _ParseTextures(track);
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
        track.trackBlocks = _ParseTRKModels(trkFile, colFile, track);
        track.globalObjects = _ParseCOLModels(colFile, track);
        track.virtualRoad = _ParseVirtualRoad(colFile);

        LogInfo("Track loaded successfully");

        return track;
    }

    template <>
    Car::MetaData Loader<PC>::_ParseGEOModels(GeoFile<PC> const &geoFile, std::map<std::string, uint32_t> const &textureIds,
                                              std::map<uint32_t, TrackTextureAsset> const &textures) {
        Car::MetaData carMetadata;
        std::set<std::string> missingTextures;
        std::vector<std::vector<glm::vec3>> const vertexReflectionNormals{GeoVertexNormals(geoFile)};

        for (auto &geoBlock : geoFile.blocks) {
            std::vector<uint32_t> indices;
            std::vector<glm::vec3> verts;
            std::vector<glm::vec3> norms;
            std::vector<glm::vec2> uvs;
            std::vector<uint32_t> texture_indices;
            std::vector<glm::vec3> reflectionNormals;
            auto const &partReflectionNormals = vertexReflectionNormals.at(geoBlock.partIdx);

            for (auto vertex : geoBlock.vertices) {
                verts.emplace_back(glm::vec3(vertex) * CAR_SCALE_FACTOR);
            }

            for (auto const &[texMapType, vertex, texName] : geoBlock.polygons) {
                // Polygon flags (TailsLab GeoPolygon "mapping"): bit 0 triangle, bit 1 UV flip, bit 2 reversed vertex order (flipped
                // normal), bit 3 colour keyed, bit 4 double sided, bits 5-7 texture animation frames
                bool const isTriangle{(texMapType & 0x1) != 0};
                bool const uvFlip{(texMapType & 0x2) != 0};

                std::string const textureName(texName, texName + 4);
                uint32_t textureId{0};
                glm::vec2 maxUV{1.f, 1.f};
                if (auto const textureIt = textureIds.find(textureName); textureIt != textureIds.end()) {
                    textureId = textureIt->second;
                    TrackTextureAsset const &texture = textures.at(textureId);
                    maxUV = {texture.maxU, texture.maxV};
                } else if (!textures.empty() && missingTextures.insert(textureName).second) {
                    LogWarning("Car texture %s is missing from the QFS", textureName.c_str());
                }

                // Texture coordinates are hardcoded in game per corner, picked by the UV flip flag (TailsLab GeoPolygon)
                std::array<glm::vec2, 4> const cornerUVs{isTriangle
                                                             ? (uvFlip ? std::array<glm::vec2, 4>{{{0, 0}, {1, 0}, {1, 1}, {1, 1}}}
                                                                       : std::array<glm::vec2, 4>{{{0, 1}, {1, 1}, {1, 0}, {1, 0}}})
                                                             : (uvFlip ? std::array<glm::vec2, 4>{{{0, 1}, {1, 1}, {1, 0}, {0, 0}}}
                                                                       : std::array<glm::vec2, 4>{{{0, 0}, {1, 0}, {1, 1}, {0, 1}}})};

                glm::vec3 normal = isTriangle
                                       ? glm::normalize(Utils::CalculateNormal(verts[vertex[0]], verts[vertex[1]], verts[vertex[2]]))
                                       : Utils::CalculateQuadNormal(verts[vertex[0]], verts[vertex[1]], verts[vertex[2]], verts[vertex[3]]);
                // Use the R/L flag to flip normals
                if (texMapType & 0x4) {
                    normal = -normal;
                }

                // A triangle doesn't use its 4th vertex
                static constexpr std::array<uint8_t, 6> quadCorners{0, 1, 2, 0, 2, 3};
                size_t const nCorners{isTriangle ? 3u : quadCorners.size()};
                for (size_t cornerIdx = 0; cornerIdx < nCorners; ++cornerIdx) {
                    uint8_t const corner{quadCorners[cornerIdx]};
                    indices.emplace_back(vertex[corner]);
                    uvs.emplace_back(cornerUVs[corner] * maxUV);
                    norms.emplace_back(normal);
                    texture_indices.emplace_back(textureId);
                    reflectionNormals.emplace_back(vertex[corner] < partReflectionNormals.size() ? partReflectionNormals[vertex[corner]]
                                                                                                 : glm::vec3(0.f));
                }
            }
            auto center = glm::vec3(glm::vec3(geoBlock.header.position) / 256.f * CAR_SCALE_FACTOR);
            carMetadata.meshes.emplace_back(std::string(PC::PART_NAMES[geoBlock.partIdx]), verts, uvs, texture_indices, norms, indices,
                                            center);
            carMetadata.meshes.back().m_reflection_normals = std::move(reflectionNormals);
        }

        return carMetadata;
    }

    template <>
    Car::MetaData Loader<PS1>::_ParseGEOModels(GeoFile<PS1> const &geoFile, std::map<std::string, uint32_t> const &textureIds,
                                               std::map<uint32_t, TrackTextureAsset> const &textures) {
        Car::MetaData carMetadata;

        for (auto &geoBlock : geoFile.blocks) {
            std::vector<uint32_t> indices;
            std::vector<glm::vec3> verts;
            std::vector<glm::vec3> norms;
            std::vector<glm::vec2> uvs;
            std::vector<uint32_t> texture_indices;

            for (auto vertex : geoBlock.vertices) {
                verts.emplace_back(glm::vec3(vertex) * CAR_SCALE_FACTOR);
            }

            for (auto const &[texMapType, vert_idx, norm_idx, uv_idx, texName] : geoBlock.polygons) {
                std::string textureName(texName, texName + 4);
                indices.emplace_back(vert_idx[0]);
                indices.emplace_back(vert_idx[1]);
                indices.emplace_back(vert_idx[2]);
                indices.emplace_back(vert_idx[0]);
                indices.emplace_back(vert_idx[2]);
                indices.emplace_back(vert_idx[3]);

                uvs.emplace_back(0.0f, 0.0f);
                uvs.emplace_back(1.0f, 0.0f);
                uvs.emplace_back(1.0f, 1.0f);
                uvs.emplace_back(0.0f, 0.0f);
                uvs.emplace_back(1.0f, 1.0f);
                uvs.emplace_back(0.0f, 1.0f);

                glm::vec3 normal =
                    Utils::CalculateQuadNormal(verts[vert_idx[0]], verts[vert_idx[1]], verts[vert_idx[2]], verts[vert_idx[3]]);
                // Use the R/L flag to flip normals
                if (texMapType & 0x4) {
                    normal = -normal;
                }

                norms.emplace_back(normal);
                norms.emplace_back(normal);
                norms.emplace_back(normal);
                norms.emplace_back(normal);
                norms.emplace_back(normal);
                norms.emplace_back(normal);

                // Texture gl_texture = car_textures[remapped_texture_ids[textureName]];
                texture_indices.emplace_back(0); // remapped_texture_ids[textureName]);
                texture_indices.emplace_back(0); // remapped_texture_ids[textureName]);
                texture_indices.emplace_back(0); // remapped_texture_ids[textureName]);
                texture_indices.emplace_back(0); // remapped_texture_ids[textureName]);
                texture_indices.emplace_back(0); // remapped_texture_ids[textureName]);
                texture_indices.emplace_back(0); // remapped_texture_ids[textureName]);
            }
            auto center = glm::vec3(geoBlock.header.position) / 256.f * CAR_SCALE_FACTOR;
            carMetadata.meshes.emplace_back(std::string(PS1::PART_NAMES[geoBlock.partIdx]), verts, uvs, texture_indices, norms, indices,
                                            center);
        }

        return carMetadata;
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

            // Get pixel data directly from FSH as RGBA
            textureAssetMap[texId] = TrackTextureAsset(texId, tex.Width(), tex.Height(), tex.ToRGBA());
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
                            TEXTURE_BLOCK polygonTexture = polyToQfsTexTable[structures[structureIdx].polygonTable[polyIdx].texture];
                            TrackTextureAsset textureAsset = track.trackTextureAssets.at(polygonTexture.texNumber);
                            // Convert the UV's into ONFS space, to enable tiling/mirroring etc based on NFS texture flags
                            std::vector<glm::vec2> uvs{{1.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 0.0f}};
                            std::vector<glm::vec2> transformedUVs = textureAsset.ScaleUVs(uvs, false, std::is_same_v<Platform, PS1>, 0);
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
                    TEXTURE_BLOCK polygonTexture = polyToQfsTexTable[rawTrackBlock.polygonTable[polyIdx].texture];
                    TrackTextureAsset textureAsset = track.trackTextureAssets.at(polygonTexture.texNumber);
                    // Convert the UV's into ONFS space, to enable tiling/mirroring etc based on NFS texture flags
                    std::vector<glm::vec2> uvs{{1.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 0.0f}};
                    std::vector<glm::vec2> transformedUVs =
                        textureAsset.ScaleUVs(uvs, false, std::is_same_v<Platform, PS1>, (polygonTexture.alignmentData >> 11) & 3);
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

            // Get VROAD forward and normal vectors, fake a right vector
            glm::vec3 right = glm::vec3(vroadEntry.rightVec) * TRACK_SCALE_FACTOR;
            glm::vec3 forward = glm::vec3(vroadEntry.fwdVec) * TRACK_SCALE_FACTOR;
            glm::vec3 normal = glm::vec3(vroadEntry.vertVec) * TRACK_SCALE_FACTOR;

            glm::vec3 leftWall = static_cast<float>(vroadEntry.leftBorder) * right * 2.f;
            glm::vec3 rightWall = static_cast<float>(vroadEntry.rightBorder) * right * 2.f;
            glm::vec3 lateralRespawn = static_cast<float>(vroadEntry.postCrashPosition) * right; // TODO: This is incorrect

            // Adjust vroadCenter to be the actual midpoint between left and right walls
            // vroadCenter += (leftWall + rightWall) / 2.f;

            virtualRoad.emplace_back(vroadCenter, glm::vec3(), normal, forward, right, leftWall, rightWall, vroadEntry.unknown2);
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

        // Parse out COL data
        for (uint32_t structureIdx = 0; structureIdx < colFile.GetExtraObjectBlock(ExtraBlockID::STRUCTURE_BLOCK_ID).nStructures;
             ++structureIdx) {
            std::vector<uint32_t> globalStructureVertexIndices;
            std::vector<glm::vec2> globalStructureUVs;
            std::vector<uint32_t> globalStructureTextureIndices;
            std::vector<glm::vec3> globalStructureVertices;
            std::vector<glm::vec4> globalStructureShadingData;
            std::vector<glm::vec3> globalStructureNormals;

            glm::ivec3 structureReferenceCoordinates = {};
            bool refCoordsFound = false;
            std::vector<AnimKeyframe> animKeyframes;
            uint16_t animDelay;

            // Find the structure reference that matches this structure
            for (auto &structure : colFile.GetExtraObjectBlock(ExtraBlockID::STRUCTURE_REF_BLOCK_A_ID).structureReferences) {
                // Only check fixed type structure references
                if (structure.structureRef == structureIdx) {
                    if (structure.recType == 1 || structure.recType == 4) {
                        structureReferenceCoordinates = structure.refCoordinates;
                        refCoordsFound = true;
                        break;
                    }
                    if (structure.recType == 3) {
                        // For now, if animated, use position 0 of animation sequence
                        structureReferenceCoordinates = structure.animKeyframes[0].pt;
                        refCoordsFound = true;
                        animKeyframes = structure.animKeyframes;
                        animDelay = structure.animDelay;
                        break;
                    }
                }
            }
            if (!refCoordsFound) {
                LogWarning("Couldn't find a reference coordinate for Structure %d in COL file", structureIdx);
            }
            for (uint16_t vertIdx = 0; vertIdx < structures[structureIdx].nVerts; ++vertIdx) {
                globalStructureVertices.emplace_back((256.f * Utils::PointToVec(structures[structureIdx].vertexTable[vertIdx])) *
                                                     TRACK_SCALE_FACTOR);
                globalStructureShadingData.emplace_back(1.0, 1.0f, 1.0f, 1.0f);
            }

            for (uint32_t polyIdx = 0; polyIdx < structures[structureIdx].nPoly; ++polyIdx) {
                // Remap the COL TextureID's using the COL texture block (XBID2)
                TEXTURE_BLOCK polygonTexture = polyToQfsTexTable[structures[structureIdx].polygonTable[polyIdx].texture];
                TrackTextureAsset textureAsset = track.trackTextureAssets.at(polygonTexture.texNumber);
                // Calculate the normal, as no provided data
                glm::vec3 normal =
                    Utils::CalculateQuadNormal(globalStructureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[0]],
                                               globalStructureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[1]],
                                               globalStructureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[2]],
                                               globalStructureVertices[structures[structureIdx].polygonTable[polyIdx].vertex[3]]);

                // TODO: Use textures alignment data to modify these UV's
                globalStructureUVs.emplace_back(1.0f * textureAsset.maxU, 1.0f * textureAsset.maxV);
                globalStructureUVs.emplace_back(0.0f * textureAsset.maxU, 1.0f * textureAsset.maxV);
                globalStructureUVs.emplace_back(0.0f * textureAsset.maxU, 0.0f * textureAsset.maxV);
                globalStructureUVs.emplace_back(1.0f * textureAsset.maxU, 1.0f * textureAsset.maxV);
                globalStructureUVs.emplace_back(0.0f * textureAsset.maxU, 0.0f * textureAsset.maxV);
                globalStructureUVs.emplace_back(1.0f * textureAsset.maxU, 0.0f * textureAsset.maxV);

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
                colEntities.emplace_back(structureIdx, EntityType::GLOBAL, globalStructureModel, 0);
            } else {
                colEntities.emplace_back(structureIdx, EntityType::GLOBAL, globalStructureModel, animKeyframes, animDelay, 0);
            }
        }

        return colEntities;
    }
    template class Loader<PS1>;

} // namespace LibOpenNFS::NFS2
