#include <sstream>
#include <string>

#include "calendar.h"
#include "cata_catch.h"
#include "flexbuffer_json.h"
#include "item.h"
#include "json.h"
#include "json_loader.h"
#include "type_id.h"
#include "veh_type.h"
#include "vehicle.h"

TEST_CASE( "vehicle_part_ramp_offset_save_round_trip", "[vehicle][ramp][save]" )
{
    const vpart_id frame( "frame" );
    vehicle_part original( frame, item( frame->base_item, calendar::turn_zero ) );
    original.mount = point_rel_ms( 3, -2 );

    // Zero is omitted in old saves. Nonzero offsets record a vehicle on a ramp.
    for( const int offset : { -1, 0, 1 } ) {
        CAPTURE( offset );
        original.precalc[0].z() = offset;
        original.precalc[1].z() = offset;

        std::ostringstream out;
        JsonOut json( out );
        original.serialize( json );
        JsonValue value = json_loader::from_string( out.str() );
        JsonObject object = value.get_object();
        CHECK( object.has_member( "z_offset" ) == ( offset != 0 ) );

        vehicle_part loaded;
        loaded.deserialize( object );
        CHECK( loaded.mount == original.mount );
        CHECK( loaded.precalc[0].z() == offset );
        CHECK( loaded.precalc[1].z() == offset );
    }
}

