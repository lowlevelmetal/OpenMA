#include "model/FileInfo.h"

#include <algorithm>
#include <format>
#include <initializer_list>
#include <map>
#include <utility>

namespace ma::model {
namespace {

// Decodes objects by member name, remembering the first error.
//
// OpenMA: what a file decodes to is bounded by its size. Objects and arrays
// can be referenced from many places (the runtime just follows the
// pointers), so a small malformed file could otherwise decode, say, one
// array of bones once per thousands of skeletons. Every decoded object or
// array element costs its size in the file (at least 4 bytes), every string
// its length and every bone and transform track also the memory it decodes
// to, out of a budget of 4 times the file's section bytes (the retail
// files spend at most a quarter of theirs).
class Decoder {
public:
    explicit Decoder(const Gr2File& file) : m_file(file) {
        for (const Gr2Section& s : file.sections())
            m_budget += 4 * std::uint64_t{s.expandedSize};
    }

    const std::string& error() const { return m_error; }
    bool ok() const { return m_error.empty(); }

    void fail(std::string message) {
        if (m_error.empty())
            m_error = std::move(message);
    }

    // Takes `bytes` from the budget; false (and the decoding fails) when it
    // is spent.
    bool spend(std::uint64_t bytes) {
        if (bytes > m_budget) {
            m_budget = 0;
            fail("gr2: the file's references decode to more data than 4 times its size");
            return false;
        }
        m_budget -= bytes;
        return true;
    }

    // An object's located members.
    class Object {
    public:
        Object(Decoder& d, const Gr2Object& o) : m_decoder(d) {
            std::string err;
            m_fields = fields(d.m_file, o, &err);
            if (!err.empty())
                d.fail(err);
        }

        const Gr2Field* find(std::string_view name) const {
            for (const auto& f : m_fields)
                if (f.member.name == name)
                    return &f;
            return nullptr;
        }

        // The member if it exists and has one of the given types.
        const Gr2Field* typed(std::string_view name, std::initializer_list<MemberType> types) const {
            const Gr2Field* f = find(name);
            if (!f)
                return nullptr;
            for (MemberType t : types)
                if (f->member.type == t)
                    return f;
            m_decoder.fail(std::format("gr2: member '{}' is a {}", name, memberTypeName(f->member.type)));
            return nullptr;
        }

        std::int32_t integer(std::string_view name, std::int32_t fallback = 0) const {
            const Gr2Field* f = typed(name, {MemberType::Int32, MemberType::UInt32});
            if (!f)
                return fallback;
            return read(m_decoder.m_file.i32(f->at), fallback);
        }

        float real(std::string_view name, float fallback = 0.0f) const {
            const Gr2Field* f = typed(name, {MemberType::Real32});
            if (!f)
                return fallback;
            return read(m_decoder.m_file.f32(f->at), fallback);
        }

        template <std::size_t N>
        std::array<float, N> reals(std::string_view name, std::array<float, N> fallback) const {
            const Gr2Field* f = typed(name, {MemberType::Real32});
            if (!f)
                return fallback;
            if (f->member.arrayWidth < 0 || static_cast<std::size_t>(f->member.arrayWidth) != N) {
                m_decoder.fail(std::format("gr2: member '{}' has {} elements, expected {}", name,
                                           f->member.arrayWidth, N));
                return fallback;
            }
            std::array<float, N> out{};
            for (std::size_t i = 0; i < N; ++i)
                out[i] = read(m_decoder.m_file.f32(f->at + static_cast<std::uint32_t>(4 * i)), fallback[i]);
            return out;
        }

        std::string string(std::string_view name) const {
            const Gr2Field* f = typed(name, {MemberType::String});
            if (!f)
                return {};
            if (!m_decoder.m_file.contains(f->at, 4)) {
                m_decoder.fail(std::format("gr2: member '{}' outside the file", name));
                return {};
            }
            if (!m_decoder.m_file.pointer(f->at))
                return {};
            const auto s = m_decoder.m_file.string(f->at);
            if (!s) {
                m_decoder.fail(std::format("gr2: string '{}' runs outside its section", name));
                return {};
            }
            if (!m_decoder.spend(s->size()))
                return {};
            return std::string(*s);
        }

        Transform transform(std::string_view name) const {
            const Gr2Field* f = typed(name, {MemberType::Transform});
            if (!f)
                return {};
            return m_decoder.transformAt(f->at);
        }

        // The objects a reference-like member leads to (empty when absent or
        // null); with `keepNulls`, null entries of an array of references
        // are kept as std::nullopt.
        std::vector<std::optional<Gr2Object>> objects(std::string_view name,
                                                      std::initializer_list<MemberType> types,
                                                      bool keepNulls = false) const {
            std::vector<std::optional<Gr2Object>> out;
            const Gr2Field* f = typed(name, types);
            if (!f)
                return out;
            if (!referencedObjects(m_decoder.m_file, *f, out, keepNulls)) {
                m_decoder.fail(std::format("gr2: member '{}' refers outside the file", name));
                out.clear();
                return out;
            }
            // Charged at the size of the first object's type (all have the
            // member's type, or the variant array's one type).
            std::uint64_t each = 4;
            for (const auto& o : out)
                if (o) {
                    each = std::max<std::uint64_t>(each, m_decoder.m_file.typeSize(o->type).value_or(0));
                    break;
                }
            if (!m_decoder.spend(each * out.size()))
                out.clear();
            return out;
        }

        std::optional<Gr2Object> reference(std::string_view name) const {
            auto objs = objects(name, {MemberType::Reference});
            if (objs.empty())
                return std::nullopt;
            return objs.front();
        }

        // Count of an array-like member without decoding it.
        std::int32_t count(std::string_view name) const {
            const Gr2Field* f = typed(name, {MemberType::ReferenceToArray, MemberType::ArrayOfReferences});
            if (!f)
                return 0;
            return read(m_decoder.m_file.i32(f->at), 0);
        }

    private:
        template <class T>
        T read(std::optional<T> v, T fallback) const {
            if (!v) {
                m_decoder.fail("gr2: member value outside the file");
                return fallback;
            }
            return *v;
        }

        Decoder& m_decoder;
        std::vector<Gr2Field> m_fields;
    };

    // granny_transform: flags, position, orientation, scale/shear.
    Transform transformAt(Gr2Ref at) {
        Transform t;
        if (!m_file.contains(at, 0x44)) {
            fail("gr2: transform outside the file");
            return t;
        }
        t.flags = *m_file.u32(at);
        for (std::uint32_t i = 0; i < 3; ++i)
            t.position[i] = *m_file.f32(at + 4 + 4 * i);
        for (std::uint32_t i = 0; i < 4; ++i)
            t.orientation[i] = *m_file.f32(at + 0x10 + 4 * i);
        for (std::uint32_t i = 0; i < 9; ++i)
            t.scaleShear[i] = *m_file.f32(at + 0x20 + 4 * i);
        return t;
    }

    // A ReferenceToArray of Real32 (a curve's knots or controls).
    std::vector<float> realArray(const Object& o, std::string_view name) {
        std::vector<float> out;
        const auto elements = o.objects(name, {MemberType::ReferenceToArray});
        if (elements.empty())
            return out;
        std::vector<Gr2Member> ms;
        if (!m_file.members(elements.front()->type, ms) || ms.size() != 1 ||
            ms[0].type != MemberType::Real32 || ms[0].arrayWidth > 1) {
            fail(std::format("gr2: '{}' is not an array of Real32", name));
            return out;
        }
        out.reserve(elements.size());
        for (const auto& e : elements)
            out.push_back(m_file.f32(e->at).value_or(0.0f));
        return out;
    }

    Curve curve(const Object& owner, std::string_view name, int dimension) {
        Curve c;
        const Gr2Field* f = owner.typed(name, {MemberType::Inline});
        if (!f || !f->member.referenceType)
            return c;
        const Object o(*this, {f->at, *f->member.referenceType});
        c.degree = o.integer("Degree");
        c.knots = realArray(o, "Knots");
        c.controls = realArray(o, "Controls");
        if (c.knots.size() > 1 && (c.degree < 0 || c.degree > 3))
            fail(std::format("gr2: curve '{}' has degree {} (the runtime evaluates 0..3)", name, c.degree));
        // A curve with controls but no knots ("uncompressed", MA 0x727f0) is
        // ignored at playback, as the runtime does.
        if (!c.knots.empty() && c.controls.size() != c.knots.size() * static_cast<std::size_t>(dimension))
            fail(std::format("gr2: curve '{}' has {} knots and {} controls for dimension {}", name,
                             c.knots.size(), c.controls.size(), dimension));
        return c;
    }

    Skeleton* skeleton(const Gr2Object& obj, FileInfo& info) {
        if (const auto it = m_skeletons.find(obj.at); it != m_skeletons.end())
            return it->second;
        auto s = std::make_unique<Skeleton>();
        const Object o(*this, obj);
        s->name = o.string("Name");
        for (const auto& b : o.objects("Bones", {MemberType::ReferenceToArray})) {
            if (!spend(sizeof(Bone)))
                break;
            const Object bo(*this, *b);
            Bone bone;
            bone.name = bo.string("Name");
            bone.parentIndex = bo.integer("ParentIndex", -1);
            bone.transform = bo.transform("Transform");
            bone.inverseWorldTransform = bo.reals<16>("InverseWorldTransform", {});
            s->bones.push_back(std::move(bone));
        }
        Skeleton* p = s.get();
        info.storage.skeletons.push_back(std::move(s));
        m_skeletons.emplace(obj.at, p);
        return p;
    }

    TrackGroup* trackGroup(const Gr2Object& obj, FileInfo& info) {
        if (const auto it = m_trackGroups.find(obj.at); it != m_trackGroups.end())
            return it->second;
        auto g = std::make_unique<TrackGroup>();
        const Object o(*this, obj);
        g->name = o.string("Name");
        for (const auto& t : o.objects("ScalarTracks", {MemberType::ReferenceToArray})) {
            const Object to(*this, *t);
            g->scalarTracks.push_back({to.string("Name"), curve(to, "ValueCurve", 1)});
        }
        for (const auto& t : o.objects("TransformTracks", {MemberType::ReferenceToArray})) {
            if (!spend(sizeof(TransformTrack)))
                break;
            const Object to(*this, *t);
            TransformTrack track;
            track.name = to.string("Name");
            track.position = curve(to, "PositionCurve", kPositionDimension);
            track.orientation = curve(to, "OrientationCurve", kOrientationDimension);
            track.scaleShear = curve(to, "ScaleShearCurve", kScaleShearDimension);
            g->transformTracks.push_back(std::move(track));
        }
        for (const auto& t : o.objects("TextTracks", {MemberType::ReferenceToArray})) {
            const Object to(*this, *t);
            TextTrack track;
            track.name = to.string("Name");
            for (const auto& e : to.objects("Entries", {MemberType::ReferenceToArray})) {
                const Object eo(*this, *e);
                track.entries.push_back({eo.real("TimeStamp"), eo.string("Text")});
            }
            g->textTracks.push_back(std::move(track));
        }
        g->initialPlacement = o.transform("InitialPlacement");
        g->accumulationFlags = o.integer("AccumulationFlags");
        g->loopTranslation = o.reals<3>("LoopTranslation", {});
        if (const auto p = o.reference("PeriodicLoop")) {
            const Object po(*this, *p);
            PeriodicLoop loop;
            loop.radius = po.real("Radius");
            loop.dAngle = po.real("dAngle");
            loop.dZ = po.real("dZ");
            loop.basisX = po.reals<3>("BasisX", {});
            loop.basisY = po.reals<3>("BasisY", {});
            loop.axis = po.reals<3>("Axis", {});
            g->periodicLoop = loop;
        }
        TrackGroup* p = g.get();
        info.storage.trackGroups.push_back(std::move(g));
        m_trackGroups.emplace(obj.at, p);
        return p;
    }

    FileInfo fileInfo() {
        FileInfo info;
        const Object root(*this, {m_file.rootObject(), m_file.rootType()});
        if (const auto a = root.reference("ArtToolInfo")) {
            const Object o(*this, *a);
            ArtToolInfo art;
            art.name = o.string("FromArtToolName");
            art.majorRevision = o.integer("ArtToolMajorRevision");
            art.minorRevision = o.integer("ArtToolMinorRevision");
            art.unitsPerMeter = o.real("UnitsPerMeter", 1.0f);
            art.origin = o.reals<3>("Origin", art.origin);
            art.rightVector = o.reals<3>("RightVector", art.rightVector);
            art.upVector = o.reals<3>("UpVector", art.upVector);
            art.backVector = o.reals<3>("BackVector", art.backVector);
            info.artToolInfo = std::move(art);
        }
        if (const auto e = root.reference("ExporterInfo")) {
            const Object o(*this, *e);
            ExporterInfo exp;
            exp.name = o.string("ExporterName");
            exp.majorRevision = o.integer("ExporterMajorRevision");
            exp.minorRevision = o.integer("ExporterMinorRevision");
            exp.customization = o.integer("ExporterCustomization");
            exp.buildNumber = o.integer("ExporterBuildNumber");
            info.exporterInfo = std::move(exp);
        }
        info.fromFileName = root.string("FromFileName");
        info.textureCount = root.count("Textures");
        info.materialCount = root.count("Materials");
        info.vertexDataCount = root.count("VertexDatas");
        info.triTopologyCount = root.count("TriTopologies");
        info.meshCount = root.count("Meshes");

        for (const auto& s : root.objects("Skeletons", {MemberType::ArrayOfReferences}, true))
            info.skeletons.push_back(s ? skeleton(*s, info) : nullptr);
        for (const auto& m : root.objects("Models", {MemberType::ArrayOfReferences}, true)) {
            if (!m) {
                info.models.push_back(nullptr);
                continue;
            }
            const Object o(*this, *m);
            auto model = std::make_unique<Model>();
            model->name = o.string("Name");
            if (const auto s = o.reference("Skeleton"))
                model->skeleton = skeleton(*s, info);
            model->initialPlacement = o.transform("InitialPlacement");
            info.models.push_back(model.get());
            info.storage.models.push_back(std::move(model));
        }
        for (const auto& g : root.objects("TrackGroups", {MemberType::ArrayOfReferences}, true))
            info.trackGroups.push_back(g ? trackGroup(*g, info) : nullptr);
        for (const auto& a : root.objects("Animations", {MemberType::ArrayOfReferences}, true)) {
            if (!a) {
                info.animations.push_back(nullptr);
                continue;
            }
            const Object o(*this, *a);
            auto anim = std::make_unique<Animation>();
            anim->name = o.string("Name");
            anim->duration = o.real("Duration");
            anim->timeStep = o.real("TimeStep");
            anim->oversampling = o.real("Oversampling", 1.0f);
            for (const auto& g : o.objects("TrackGroups", {MemberType::ArrayOfReferences}, true))
                anim->trackGroups.push_back(g ? trackGroup(*g, info) : nullptr);
            info.animations.push_back(anim.get());
            info.storage.animations.push_back(std::move(anim));
        }
        return info;
    }

private:
    const Gr2File& m_file;
    std::string m_error;
    std::uint64_t m_budget = 0;
    std::map<Gr2Ref, Skeleton*> m_skeletons;
    std::map<Gr2Ref, TrackGroup*> m_trackGroups;
};

} // namespace

std::optional<FileInfo> readFileInfo(const Gr2File& file, std::string* error) {
    Decoder d(file);
    FileInfo info = d.fileInfo();
    if (!d.ok()) {
        if (error)
            *error = d.error();
        return std::nullopt;
    }
    return info;
}

std::optional<FileInfo> loadFileInfo(std::span<const std::byte> bytes, std::string* error) {
    const auto file = Gr2File::parse(bytes, error);
    if (!file)
        return std::nullopt;
    return readFileInfo(*file, error);
}

// MA 0x79170 Granny::granny_memory::fn_79170.
bool namesEqualNoCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z')
            ca = static_cast<char>(ca + ('a' - 'A'));
        if (cb >= 'A' && cb <= 'Z')
            cb = static_cast<char>(cb + ('a' - 'A'));
        if (ca != cb)
            return false;
    }
    return true;
}

// MA 0x72300 Granny::granny_misc::fn_72300.
bool findBoneByName(const Skeleton* skeleton, std::string_view name, int& index) {
    if (!skeleton)
        return false;
    index = 0;
    const int count = static_cast<int>(skeleton->bones.size());
    for (; index < count; ++index)
        if (namesEqualNoCase(name, skeleton->bones[static_cast<std::size_t>(index)].name))
            return true;
    return false;
}

// MA 0x72810 Granny::granny_file_info::fn_72810.
bool findTrackGroupForModel(const Animation& animation, std::string_view modelName, int& index) {
    index = 0;
    const int count = static_cast<int>(animation.trackGroups.size());
    for (; index < count; ++index) {
        const TrackGroup* g = animation.trackGroups[static_cast<std::size_t>(index)];
        if (g && namesEqualNoCase(g->name, modelName))
            return true;
    }
    return false;
}

} // namespace ma::model
