
#pragma once

#include "CoreMinimal.h"

/**
 * Versioned JSON document contract for machine designs.
 *
 * The document schema version is independent of the
 * internal machine design schema and definition versions.
 *
 * All field names are part of the persistence contract.
 * Changing them requires an explicit compatibility decision.
 */
struct MACHINEBUILDER_API FMachineDesignJsonSchema
{
    // =================================================
    // FORMAT IDENTITY
    // =================================================

    static constexpr int32 CurrentSchemaVersion = 1;

    static constexpr int32 MinimumSupportedSchemaVersion = 1;

    static constexpr const TCHAR* FormatIdentifier =
        TEXT("MachineBuilder.MachineDesign");

    static constexpr const TCHAR* FileExtension =
        TEXT(".mbdesign.json");

    // =================================================
    // DOCUMENT LIMITS
    // =================================================

    static constexpr int64 MaxJsonSizeBytes =
        32LL * 1024LL * 1024LL;

    static constexpr int32 MaxJsonNestingDepth = 32;

    static constexpr int32 MaxNodeCount = 10000;

    static constexpr int32 MaxConnectionCount = 50000;

    static constexpr int32 MaxDisplayNameLength = 128;

    static constexpr int32 MaxDescriptionLength = 8192;

    static constexpr int32 MaxSocketNameLength = 128;

    // GUID in canonical hyphenated representation.
    static constexpr int32 GuidStringLength = 36;

    // =================================================
    // ROOT DOCUMENT FIELDS
    // =================================================

    static constexpr const TCHAR* Format =
        TEXT("format");

    static constexpr const TCHAR* SchemaVersion =
        TEXT("schemaVersion");

    static constexpr const TCHAR* Design =
        TEXT("design");

    // =================================================
    // DESIGN METADATA
    // =================================================

    static constexpr const TCHAR* MachineDesignId =
        TEXT("machineDesignId");

    static constexpr const TCHAR* RevisionId =
        TEXT("revisionId");

    static constexpr const TCHAR* ParentRevisionId =
        TEXT("parentRevisionId");

    static constexpr const TCHAR* DisplayName =
        TEXT("displayName");

    static constexpr const TCHAR* Description =
        TEXT("description");

    // =================================================
    // DESIGN TOPOLOGY
    // =================================================

    static constexpr const TCHAR* Nodes =
        TEXT("nodes");

    static constexpr const TCHAR* Connections =
        TEXT("connections");

    // =================================================
    // NODE FIELDS
    // =================================================

    static constexpr const TCHAR* NodeId =
        TEXT("nodeId");

    static constexpr const TCHAR* Definition =
        TEXT("definition");

    static constexpr const TCHAR* DefinitionId =
        TEXT("id");

    static constexpr const TCHAR* DefinitionVersion =
        TEXT("version");

    static constexpr const TCHAR* Transform =
        TEXT("transform");

    // =================================================
    // TRANSFORM FIELDS
    // =================================================

    static constexpr const TCHAR* Translation =
        TEXT("translation");

    static constexpr const TCHAR* Rotation =
        TEXT("rotation");

    static constexpr const TCHAR* Scale =
        TEXT("scale");

    static constexpr int32 TranslationComponentCount = 3;

    static constexpr int32 RotationComponentCount = 4;

    static constexpr int32 ScaleComponentCount = 3;

    // =================================================
    // CONNECTION FIELDS
    // =================================================

    static constexpr const TCHAR* ConnectionId =
        TEXT("connectionId");

    static constexpr const TCHAR* NodeA =
        TEXT("nodeA");

    static constexpr const TCHAR* SocketA =
        TEXT("socketA");

    static constexpr const TCHAR* NodeB =
        TEXT("nodeB");

    static constexpr const TCHAR* SocketB =
        TEXT("socketB");

    static constexpr const TCHAR* ConnectionType =
        TEXT("type");

    // =================================================
    // STABLE CONNECTION TYPE TOKENS
    // =================================================

    static constexpr const TCHAR* StructuralToken =
        TEXT("Structural");

    static constexpr const TCHAR* FixedToken =
        TEXT("Fixed");

    static constexpr const TCHAR* RevoluteToken =
        TEXT("Revolute");

    static constexpr const TCHAR* PrismaticToken =
        TEXT("Prismatic");

    static constexpr const TCHAR* BallSocketToken =
        TEXT("BallSocket");

    static constexpr const TCHAR* ElectricalToken =
        TEXT("Electrical");

    static constexpr const TCHAR* DataToken =
        TEXT("Data");

    // =================================================
    // VERSION SUPPORT
    // =================================================

    static bool IsSupportedSchemaVersion(
        int32 Version
    )
    {
        // No migration support in schema version 1.
        return Version == CurrentSchemaVersion;
    }
};
