
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Persistence/MachineDesignPersistenceTypes.h"
#include "Persistence/MachineDesignJsonSchema.h"

namespace MachineDesignPersistenceContractTests
{
    using FResult = FMachineDesignPersistenceResult;
    using FSchema = FMachineDesignJsonSchema;

    using EStatus = EMachineDesignPersistenceStatus;
    using ESeverity = EMachineDesignValidationSeverity;
    using ECode = EMachineDesignValidationCode;

    static FMachineDesignValidationReport MakeWarningReport()
    {
        FMachineDesignValidationReport Report;

        Report.AddIssue(
            ESeverity::Warning,
            ECode::MissingPartDefinition,
            FText::FromString(
                TEXT("Part definition is unavailable.")
            ),
            FGuid::NewGuid()
        );

        return Report;
    }

    static FMachineDesignValidationReport MakeErrorReport()
    {
        FMachineDesignValidationReport Report;

        Report.AddIssue(
            ESeverity::Error,
            ECode::InvalidNodeID,
            FText::FromString(
                TEXT("Invalid node identifier.")
            )
        );

        return Report;
    }
}

#define MB_PERSISTENCE_CONTRACT_TEST(TestName) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST( \
        FMachinePersistenceContract##TestName##Test, \
        "MachineBuilder.Persistence.Contract." #TestName, \
        EAutomationTestFlags::EditorContext | \
        EAutomationTestFlags::EngineFilter \
    ) \
    bool FMachinePersistenceContract##TestName##Test::RunTest( \
        const FString& Parameters \
    )

// =========================================================
// DEFAULT RESULT
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(DefaultResult)
{
    using namespace MachineDesignPersistenceContractTests;

    const FResult Result;

    TestTrue(
        TEXT("Default status is NotExecuted"),
        Result.Status == EStatus::NotExecuted
    );

    TestFalse(
        TEXT("Default result is not successful"),
        Result.IsSuccess()
    );

    TestFalse(
        TEXT("Default result has no warnings"),
        Result.HasWarnings()
    );

    TestTrue(
        TEXT("Default message is empty"),
        Result.Message.IsEmpty()
    );

    TestTrue(
        TEXT("Default field path is empty"),
        Result.FieldPath.IsEmpty()
    );

    TestTrue(
        TEXT("Default file path is empty"),
        Result.FilePath.IsEmpty()
    );

    TestEqual(
        TEXT("Default node count is zero"),
        Result.NodeCount,
        0
    );

    TestEqual(
        TEXT("Default connection count is zero"),
        Result.ConnectionCount,
        0
    );

    TestEqual(
        TEXT("Default JSON size is zero"),
        Result.JsonSizeBytes,
        int64(0)
    );

    TestEqual(
        TEXT("Default validation report is empty"),
        Result.ValidationReport.GetIssueCount(),
        0
    );

    return true;
}

// =========================================================
// SUCCESS RESULT
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(SuccessResult)
{
    using namespace MachineDesignPersistenceContractTests;

    const FMachineDesignValidationReport Report;

    const FResult Result = FResult::MakeSuccess(
        25,
        40,
        16384,
        Report
    );

    TestTrue(
        TEXT("Status is Success"),
        Result.Status == EStatus::Success
    );

    TestTrue(
        TEXT("Result is successful"),
        Result.IsSuccess()
    );

    TestFalse(
        TEXT("Result has no warnings"),
        Result.HasWarnings()
    );

    TestFalse(
        TEXT("Success message is provided"),
        Result.Message.IsEmpty()
    );

    TestEqual(
        TEXT("Node count is preserved"),
        Result.NodeCount,
        25
    );

    TestEqual(
        TEXT("Connection count is preserved"),
        Result.ConnectionCount,
        40
    );

    TestEqual(
        TEXT("JSON byte size is preserved"),
        Result.JsonSizeBytes,
        int64(16384)
    );

    TestEqual(
        TEXT("Validation report is preserved"),
        Result.ValidationReport.GetIssueCount(),
        0
    );

    return true;
}

// =========================================================
// SUCCESS WITH WARNINGS
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(SuccessWithWarnings)
{
    using namespace MachineDesignPersistenceContractTests;

    const FMachineDesignValidationReport Report =
        MakeWarningReport();

    const FResult Result = FResult::MakeSuccess(
        3,
        2,
        2048,
        Report
    );

    TestTrue(
        TEXT("Status is SuccessWithWarnings"),
        Result.Status == EStatus::SuccessWithWarnings
    );

    TestTrue(
        TEXT("Warnings do not prevent success"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Warnings are reported"),
        Result.HasWarnings()
    );

    TestEqual(
        TEXT("Warning count is preserved"),
        Result.ValidationReport.GetWarningCount(),
        1
    );

    TestTrue(
        TEXT("Original warning code is preserved"),
        Result.ValidationReport.HasIssue(
            ECode::MissingPartDefinition
        )
    );

    TestEqual(
        TEXT("All nodes remain represented"),
        Result.NodeCount,
        3
    );

    TestEqual(
        TEXT("All connections remain represented"),
        Result.ConnectionCount,
        2
    );

    return true;
}

// =========================================================
// INFORMATIONAL DIAGNOSTICS
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(SuccessWithInfo)
{
    using namespace MachineDesignPersistenceContractTests;

    FMachineDesignValidationReport Report;

    Report.AddIssue(
        ESeverity::Info,
        ECode::EmptyDesign,
        FText::FromString(
            TEXT("The machine design is empty.")
        )
    );

    const FResult Result = FResult::MakeSuccess(
        0,
        0,
        512,
        Report
    );

    TestTrue(
        TEXT("Information does not prevent success"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Informational result uses Success status"),
        Result.Status == EStatus::Success
    );

    TestFalse(
        TEXT("Information is not treated as a warning"),
        Result.HasWarnings()
    );

    TestEqual(
        TEXT("Information is preserved"),
        Result.ValidationReport.GetSeverityCount(
            ESeverity::Info
        ),
        1
    );

    TestTrue(
        TEXT("Empty design diagnostic is preserved"),
        Result.ValidationReport.HasIssue(
            ECode::EmptyDesign
        )
    );

    return true;
}

// =========================================================
// SUCCESS MUST NOT CONTAIN VALIDATION ERRORS
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(RejectSuccessWithErrors)
{
    using namespace MachineDesignPersistenceContractTests;

    FMachineDesignValidationReport Report =
        MakeErrorReport();

    Report.Append(MakeWarningReport());

    const FResult Result = FResult::MakeSuccess(
        10,
        15,
        4096,
        Report
    );

    TestFalse(
        TEXT("Validation errors prevent success"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Status is ValidationFailed"),
        Result.Status == EStatus::ValidationFailed
    );

    TestTrue(
        TEXT("Validation errors are preserved"),
        Result.ValidationReport.HasErrors()
    );

    TestTrue(
        TEXT("Validation warnings are preserved"),
        Result.HasWarnings()
    );

    TestEqual(
        TEXT("Failed result publishes no node count"),
        Result.NodeCount,
        0
    );

    TestEqual(
        TEXT("Failed result publishes no connection count"),
        Result.ConnectionCount,
        0
    );

    TestEqual(
        TEXT("Failed result publishes no successful JSON size"),
        Result.JsonSizeBytes,
        int64(0)
    );

    TestFalse(
        TEXT("Failure message is provided"),
        Result.Message.IsEmpty()
    );

    return true;
}

// =========================================================
// FAILURE DIAGNOSTICS
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(FailureResult)
{
    using namespace MachineDesignPersistenceContractTests;

    const FString FieldPath =
        TEXT("$.design.nodes[3].definition.version");

    const FString FilePath =
        TEXT("Saved/MachineDesigns/Test.mbdesign.json");

    const FText Message = FText::FromString(
        TEXT("Definition version must be greater than zero.")
    );

    const FResult Result = FResult::MakeFailure(
        EStatus::InvalidFieldValue,
        Message,
        FieldPath,
        FilePath
    );

    TestFalse(
        TEXT("Failure is not successful"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("Failure status is preserved"),
        Result.Status == EStatus::InvalidFieldValue
    );

    TestEqual(
        TEXT("Failure message is preserved"),
        Result.Message.ToString(),
        Message.ToString()
    );

    TestEqual(
        TEXT("JSON field path is preserved"),
        Result.FieldPath,
        FieldPath
    );

    TestEqual(
        TEXT("File path is preserved"),
        Result.FilePath,
        FilePath
    );

    TestEqual(
        TEXT("Failed operation has no processed nodes"),
        Result.NodeCount,
        0
    );

    TestEqual(
        TEXT("Failed operation has no processed connections"),
        Result.ConnectionCount,
        0
    );

    return true;
}

// =========================================================
// INVALID FAILURE STATUS
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(RejectInvalidFailureStatus)
{
    using namespace MachineDesignPersistenceContractTests;

    const EStatus InvalidFailureStatuses[] =
    {
        EStatus::NotExecuted,
        EStatus::Success,
        EStatus::SuccessWithWarnings
    };

    for (const EStatus Status : InvalidFailureStatuses)
    {
        const FResult Result = FResult::MakeFailure(
            Status,
            FText::FromString(
                TEXT("Invalid failure request.")
            )
        );

        TestFalse(
            TEXT("Invalid failure request cannot succeed"),
            Result.IsSuccess()
        );

        TestTrue(
            TEXT("Invalid failure status is replaced"),
            Result.Status == EStatus::InvalidFieldValue
        );

        TestFalse(
            TEXT("Diagnostic message is provided"),
            Result.Message.IsEmpty()
        );
    }

    return true;
}

// =========================================================
// SCHEMA VERSION SUPPORT
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(SchemaVersionSupport)
{
    using namespace MachineDesignPersistenceContractTests;

    TestEqual(
        TEXT("Current schema version is 1"),
        FSchema::CurrentSchemaVersion,
        1
    );

    TestEqual(
        TEXT("Minimum supported schema version is 1"),
        FSchema::MinimumSupportedSchemaVersion,
        1
    );

    TestTrue(
        TEXT("Current schema version is supported"),
        FSchema::IsSupportedSchemaVersion(1)
    );

    const int32 UnsupportedVersions[] =
    {
        -1,
        0,
        2,
        100,
        MAX_int32
    };

    for (const int32 Version : UnsupportedVersions)
    {
        TestFalse(
            TEXT("Unsupported schema version is rejected"),
            FSchema::IsSupportedSchemaVersion(Version)
        );
    }

    return true;
}

// =========================================================
// SCHEMA FIELD CONTRACT
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(SchemaConstants)
{
    using namespace MachineDesignPersistenceContractTests;

    TestEqual(
        TEXT("Stable format identifier"),
        FString(FSchema::FormatIdentifier),
        FString(TEXT("MachineBuilder.MachineDesign"))
    );

    TestEqual(
        TEXT("Stable file extension"),
        FString(FSchema::FileExtension),
        FString(TEXT(".mbdesign.json"))
    );

    struct FExpectedField
    {
        const TCHAR* Actual;
        const TCHAR* Expected;
    };

    const FExpectedField Fields[] =
    {
        { FSchema::Format, TEXT("format") },
        { FSchema::SchemaVersion, TEXT("schemaVersion") },
        { FSchema::Design, TEXT("design") },

        { FSchema::MachineDesignId, TEXT("machineDesignId") },
        { FSchema::RevisionId, TEXT("revisionId") },
        { FSchema::ParentRevisionId, TEXT("parentRevisionId") },
        { FSchema::DisplayName, TEXT("displayName") },
        { FSchema::Description, TEXT("description") },

        { FSchema::Nodes, TEXT("nodes") },
        { FSchema::Connections, TEXT("connections") },

        { FSchema::NodeId, TEXT("nodeId") },
        { FSchema::Definition, TEXT("definition") },
        { FSchema::DefinitionId, TEXT("id") },
        { FSchema::DefinitionVersion, TEXT("version") },
        { FSchema::Transform, TEXT("transform") },

        { FSchema::Translation, TEXT("translation") },
        { FSchema::Rotation, TEXT("rotation") },
        { FSchema::Scale, TEXT("scale") },

        { FSchema::ConnectionId, TEXT("connectionId") },
        { FSchema::NodeA, TEXT("nodeA") },
        { FSchema::SocketA, TEXT("socketA") },
        { FSchema::NodeB, TEXT("nodeB") },
        { FSchema::SocketB, TEXT("socketB") },
        { FSchema::ConnectionType, TEXT("type") }
    };

    for (const FExpectedField& Field : Fields)
    {
        TestEqual(
            FString::Printf(
                TEXT("Stable JSON field: %s"),
                Field.Expected
            ),
            FString(Field.Actual),
            FString(Field.Expected)
        );
    }

    TestEqual(
        TEXT("Translation contains three components"),
        FSchema::TranslationComponentCount,
        3
    );

    TestEqual(
        TEXT("Quaternion contains four components"),
        FSchema::RotationComponentCount,
        4
    );

    TestEqual(
        TEXT("Scale contains three components"),
        FSchema::ScaleComponentCount,
        3
    );

    TestEqual(
        TEXT("Canonical GUID contains 36 characters"),
        FSchema::GuidStringLength,
        36
    );

    return true;
}

// =========================================================
// DOCUMENT LIMITS
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(SchemaLimits)
{
    using namespace MachineDesignPersistenceContractTests;

    TestEqual(
        TEXT("Maximum JSON size is 32 MiB"),
        FSchema::MaxJsonSizeBytes,
        int64(32 * 1024 * 1024)
    );

    TestEqual(
        TEXT("Maximum nesting depth is 32"),
        FSchema::MaxJsonNestingDepth,
        32
    );

    TestEqual(
        TEXT("Maximum node count is 10000"),
        FSchema::MaxNodeCount,
        10000
    );

    TestEqual(
        TEXT("Maximum connection count is 50000"),
        FSchema::MaxConnectionCount,
        50000
    );

    TestEqual(
        TEXT("Maximum display name length is 128"),
        FSchema::MaxDisplayNameLength,
        128
    );

    TestEqual(
        TEXT("Maximum description length is 8192"),
        FSchema::MaxDescriptionLength,
        8192
    );

    TestEqual(
        TEXT("Maximum socket name length is 128"),
        FSchema::MaxSocketNameLength,
        128
    );

    return true;
}

// =========================================================
// STABLE CONNECTION TYPE TOKENS
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(ConnectionTypeTokens)
{
    using namespace MachineDesignPersistenceContractTests;

    struct FExpectedToken
    {
        const TCHAR* Actual;
        const TCHAR* Expected;
    };

    const FExpectedToken Tokens[] =
    {
        { FSchema::StructuralToken, TEXT("Structural") },
        { FSchema::FixedToken, TEXT("Fixed") },
        { FSchema::RevoluteToken, TEXT("Revolute") },
        { FSchema::PrismaticToken, TEXT("Prismatic") },
        { FSchema::BallSocketToken, TEXT("BallSocket") },
        { FSchema::ElectricalToken, TEXT("Electrical") },
        { FSchema::DataToken, TEXT("Data") }
    };

    TSet<FString> UniqueTokens;

    for (const FExpectedToken& Token : Tokens)
    {
        const FString Value(Token.Actual);

        TestFalse(
            TEXT("Connection token is not empty"),
            Value.IsEmpty()
        );

        TestEqual(
            TEXT("Connection token remains stable"),
            Value,
            FString(Token.Expected)
        );

        TestFalse(
            TEXT("Connection token is unique"),
            UniqueTokens.Contains(Value)
        );

        UniqueTokens.Add(Value);
    }

    TestEqual(
        TEXT("Seven unique connection tokens exist"),
        UniqueTokens.Num(),
        7
    );

    return true;
}

// =========================================================
// STATUS CLASSIFICATION
// =========================================================

MB_PERSISTENCE_CONTRACT_TEST(ResultStatusClassification)
{
    using namespace MachineDesignPersistenceContractTests;

    const EStatus FailureStatuses[] =
    {
        EStatus::InvalidExecutionThread,
        EStatus::InvalidDesign,
        EStatus::ValidationFailed,
        EStatus::InvalidJson,
        EStatus::InvalidFormat,
        EStatus::UnsupportedSchemaVersion,
        EStatus::MissingRequiredField,
        EStatus::InvalidFieldType,
        EStatus::InvalidFieldValue,
        EStatus::DuplicateField,
        EStatus::LimitExceeded,
        EStatus::SerializationFailed,
        EStatus::InvalidFilePath,
        EStatus::FileNotFound,
        EStatus::FileReadFailed,
        EStatus::FileWriteFailed,
        EStatus::FileBackupFailed,
        EStatus::FileReplaceFailed
    };

    for (const EStatus Status : FailureStatuses)
    {
        const FResult Result = FResult::MakeFailure(
            Status,
            FText::FromString(
                TEXT("Expected failure.")
            )
        );

        TestTrue(
            TEXT("Failure status remains unchanged"),
            Result.Status == Status
        );

        TestFalse(
            TEXT("Failure status does not represent success"),
            Result.IsSuccess()
        );

        TestFalse(
            TEXT("Failure without diagnostics has no warnings"),
            Result.HasWarnings()
        );
    }

    FResult Result;

    Result.Status = EStatus::Success;

    TestTrue(
        TEXT("Success status is successful"),
        Result.IsSuccess()
    );

    TestFalse(
        TEXT("Success status has no warnings"),
        Result.HasWarnings()
    );

    Result.Status = EStatus::SuccessWithWarnings;

    TestTrue(
        TEXT("SuccessWithWarnings status is successful"),
        Result.IsSuccess()
    );

    TestTrue(
        TEXT("SuccessWithWarnings reports warnings"),
        Result.HasWarnings()
    );

    return true;
}

#undef MB_PERSISTENCE_CONTRACT_TEST

#endif
