#include <array>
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

TEST_CASE( "vehicle_part_deck_and_ramp_offsets_save_round_trip", "[vehicle][ramp][save]" )
{
    const vpart_id frame( "frame" );
    vehicle_part original( frame, item( frame->base_item, calendar::turn_zero ) );
    original.mount = point_rel_ms( 3, -2 );

    // Old saves omit both zero values.  Deck and ramp offsets must be independent.
    for( const int deck : std::array<int, 3>{ -1, 0, 1 } ) {
        for( const int ramp : std::array<int, 3>{ -1, 0, 1 } ) {
            CAPTURE( deck, ramp );
            original.mount_z = deck;
            original.precalc[0].z() = ramp;
            original.precalc[1].z() = ramp;

            std::ostringstream out;
            JsonOut json( out );
            original.serialize( json );
            JsonValue value = json_loader::from_string( out.str() );
            JsonObject object = value.get_object();
            CHECK( object.has_member( "mount_dz" ) == ( deck != 0 ) );
            CHECK( object.has_member( "z_offset" ) == ( ramp != 0 ) );

            vehicle_part loaded;
            // Loading a legacy save must reset even a previously nonzero deck.
            loaded.mount_z = 7;
            loaded.deserialize( object );
            CHECK( loaded.mount == original.mount );
            CHECK( loaded.mount_z == deck );
            CHECK( loaded.precalc[0].z() == ramp );
            CHECK( loaded.precalc[1].z() == ramp );
        }
    }
}
