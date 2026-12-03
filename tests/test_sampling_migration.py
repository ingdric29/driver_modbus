"""Pure tests for view preservation; live MariaDB tests run in the sampling SQL profile."""
import importlib.util
from pathlib import Path
import unittest
spec = importlib.util.spec_from_file_location('migration', Path(__file__).resolve().parents[1] / 'tools/migrate-sampling-period.py')
migration = importlib.util.module_from_spec(spec)
spec.loader.exec_module(migration)


class MigrationTests(unittest.TestCase):
    def test_preserve_projection_security_and_filters(self):
        ddl = ('CREATE ALGORITHM=UNDEFINED DEFINER=`root`@`localhost` SQL SECURITY DEFINER VIEW `qrytablacom` AS '
               'select `d`.`id` AS `id`,`r`.`periodo` AS `periodo`,\'FROM text\' AS `note` '
               'from (`tbdispositivos` `d` join `tbregistros` `r` on (`d`.`modelo`=`r`.`modelo`)) '
               'where `d`.`habilitar`=1 order by `d`.`id`')
        actual = migration.extend_view(ddl)
        self.assertTrue(actual.startswith('CREATE OR REPLACE ALGORITHM=UNDEFINED DEFINER=`root`@`localhost` SQL SECURITY DEFINER'))
        addition = ', `r`.`periodo_lectura` AS `periodo_lectura`'
        self.assertIn(addition, actual)
        self.assertEqual(actual.replace('CREATE OR REPLACE ', 'CREATE ', 1).replace(addition, ''), ddl)

    def test_from_in_subquery_is_not_the_projection_boundary(self):
        ddl = 'CREATE VIEW qrytablacom AS SELECT r.periodo AS periodo, (SELECT MAX(id) FROM other) AS n FROM tbregistros r'
        self.assertIn('AS n, r.`periodo_lectura` AS `periodo_lectura` FROM tbregistros', migration.extend_view(ddl))

    def test_unsupported_projection_rejected(self):
        for ddl in ('CREATE VIEW v AS SELECT * FROM tbregistros',
                    'CREATE VIEW v AS SELECT r.periodo AS periodo FROM tbregistros r UNION SELECT r.periodo AS periodo FROM tbregistros r',
                    'CREATE VIEW v AS SELECT r.periodo AS periodo, r.periodo_lectura AS periodo_lectura FROM tbregistros r'):
            with self.assertRaises(ValueError):
                migration.extend_view(ddl)


if __name__ == '__main__':
    unittest.main()
