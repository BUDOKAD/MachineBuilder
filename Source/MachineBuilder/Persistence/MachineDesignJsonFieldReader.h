
#pragma once

#include "CoreMinimal.h"
#include "Data/MachineDataTypes.h"
#include "Persistence/MachineDesignPersistenceTypes.h"

class FJsonObject;
class FJsonValue;

/**
 * Strict reader for machine design JSON fields.
 *
 * Expects a JSON object tree created from a document
 * that has already passed the JSON Document Guard.
 *
 * Preserves the first failure and its field path.
 * Individual output parameters remain unchanged
 * when a read operation fails.
 */
class FMachineDesignJsonFieldReader
{
public:

    FMachineDesignJsonFieldReader();

    const FMachineDesignPersistenceResult& GetResult() const;

    bool HasFailed() const;

    bool ReadObject(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        TSharedPtr<FJsonObject>& OutValue
    );

    bool ReadArray(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        int32 MaxCount,
        TArray<TSharedPtr<FJsonValue>>& OutValue
    );

    bool ReadString(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        int32 MaxLength,
        FString& OutValue
    );

    bool ReadInt32(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        int32 Minimum,
        int32 Maximum,
        int32& OutValue
    );

    bool ReadGuid(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        FGuid& OutValue
    );

    bool ReadNullableGuid(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        FGuid& OutValue
    );

    bool ReadNumberArray(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        int32 ExpectedCount,
        TArray<double>& OutValue
    );

    bool ReadTransform(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        FTransform& OutValue
    );

    bool ReadDefinitionIdentity(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        FMachinePartDefinitionIdentity& OutValue
    );

    bool ReadSocketName(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        FName& OutValue
    );

    bool ReadConnectionType(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        EConnectionType& OutValue
    );

private:

    FMachineDesignPersistenceResult Result;

    bool ReadRequiredField(
        const FJsonObject& Object,
        const TCHAR* Field,
        const FString& ObjectPath,
        TSharedPtr<FJsonValue>& OutValue
    );

    bool ParseGuidValue(
        const FString& Value,
        const FString& FieldPath,
        FGuid& OutValue
    );

    bool Reject(
        EMachineDesignPersistenceStatus Status,
        const FString& Message,
        const FString& FieldPath
    );

    static FString MakeFieldPath(
        const FString& ObjectPath,
        const TCHAR* Field
    );

    static bool IsValidText(
        const FString& Value
    );
};
